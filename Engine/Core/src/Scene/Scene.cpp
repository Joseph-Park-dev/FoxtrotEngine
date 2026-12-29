// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

/**
 * @file Scene.cpp
 * @brief Implements the `Scene` runtime container managing lifetime, update, and rendering of `Actor` instances.
 *
 * The `Scene` holds active and pending actors, coordinates their initialization, input processing,
 * update phases (Update/LateUpdate), and rendering. It also enforces insertion ordering by draw order
 * and performs event-driven actor addition/removal.
 *
 * Memory Ownership:
 * - The `Scene` owns `Actor` pointers stored in `mActors` and `mPendingActors`. It is responsible for deleting them.
 * - `DeleteAll()` releases all owned actors and clears arrays.
 *
 * Threading/Update Notes:
 * - `mIsUpdatingActors` guards against mutating the actor list while iterating during update. New actors are queued
 *   in `mPendingActors` and applied via `ProcessEvent()` -> `AddPendingActors()`.
 */

#include "Scene/Scene.h"

#include <algorithm>

#include "Actor/Actor.h"
#include "Manager/EventManager.h"
#include "Manager/PluginManager.h"
#include "TemplateFunctions.h"
#include "Actor/Transform.h"

namespace Core
{
	namespace
	{
		ActorDestroyedFn gOnActorDestroyed = nullptr;
	}

	/// @brief Registers the callback invoked before an actor is deleted.
	void SetOnActorDestroyed(ActorDestroyedFn callback)
	{
		gOnActorDestroyed = callback;
	}

	/// @brief Notifies listeners that an actor is about to be deleted.
	void NotifyActorDestroyed(Common::IActor* actor)
	{
		if (gOnActorDestroyed && actor)
			gOnActorDestroyed(actor);
	}

	/// @brief Constructs a `Scene` with empty actor containers.
	/// Initializes the active and pending actor lists and sets updating flag to false.
	/// @note Initializes the :Scene base or delegates to its constructor.
	Scene::Scene()
		: mIsUpdatingActors(false)
		, mActors(DBG_NEW Common::FTDS::DynamicArray<Common::IActor*>)
		, mPendingActors(DBG_NEW Common::FTDS::DynamicArray<Common::IActor*>)
	{
	}

	/// @brief Destructor. Cleans up all actors and internal containers.
	/// Calls `DeleteAll()` to delete owned actors, then deletes container instances.
	Scene::~Scene()
	{
		DeleteAll();
		delete mActors;
		delete mPendingActors;
	}

	/// @brief Finds an actor by unique identifier.
	/// @param id Unique actor ID to search for.
	/// @return Pointer to the actor if found; otherwise `nullptr`.
	Common::IActor* Scene::FindActor(int id)
	{
		for (auto iter = mActors->Begin(); iter != mActors->End(); ++iter)
		{
			if ((*iter)->GetID() == id)
				return (*iter);
			else
				continue;
		}
		return nullptr;
	}

	/// @brief Finds an actor by name with optional filter to exclude a specific actor.
	/// @param name Actor name to search for.
	/// @param filter Optional actor pointer to exclude from match (commonly the caller).
	/// @return Pointer to the actor if found; otherwise `nullptr`.
	Common::IActor* Scene::FindActor(Common::FTDS::String& name, Common::IActor* filter)
	{
		for (auto iter = mActors->Begin(); iter != mActors->End(); ++iter)
		{
			if (!*iter)
				continue;
			if ((*iter)->GetName().Equal(name.C_Str()))
				if ((*iter) != filter)
					return (*iter);
				else
					continue;
			else
				continue;
		}
		return nullptr;
	}

	/// @brief Overload for finding an actor by C-string name with optional filter.
	/// @param name Null-terminated string name.
	/// @param filter Optional actor pointer to exclude.
	/// @return Pointer to the actor if found; otherwise `nullptr`.
	Common::IActor* Scene::FindActor(const char* name, Common::IActor* filter)
	{
		if (!name)
			return nullptr;

		Common::FTDS::String str(name);
		return FindActor(str, filter);
	}

	/// @brief Returns the name used by this scene.
	/// @return Borrowed access to the name.
	const Common::FTDS::String& Scene::GetName()
	{
		return mSceneName;
	}

	/// @brief Indicates if the scene is currently iterating/updating actors.
	/// @return True if within `Update()` loop; otherwise false.
	const bool Scene::GetIsUpdatingActors() const
	{
		return mIsUpdatingActors;
	}

	/// @brief Gets a const pointer to the active actors container.
	/// @return Const pointer to `Common::FTDS::DynamicArray<Actor*>`.
	/// Note: Do not mutate actors via this container during update; use event processing.
	const Common::FTDS::DynamicArray<Common::IActor*>* Scene::GetActors() const
	{
		return mActors;
	}

	/// @brief Updates the name used by subsequent operations.
	/// @param name Replacement name.
	void Scene::SetName(const Common::FTDS::String&& name)
	{
		mSceneName.Assign(name);
	}

	/// @brief Provides a reference to the active actors container pointer.
	/// @return Reference to `Common::FTDS::DynamicArray<Actor*>*` for advanced management.
	/// Warning: Ownership and lifetime are managed internally; avoid replacing the container unless intended.
	/// @note Changes through the returned reference affect this object's stored state.
	Common::FTDS::DynamicArray<Common::IActor*>*& Scene::Actors()
	{
		return mActors;
	}

	/// @brief Adds an actor to the scene.
	/// @param actor Newly created actor pointer (owned by the scene after addition).
	/// Behavior:
	/// - If currently updating, actor is queued in `mPendingActors`.
	/// - Otherwise, actor is inserted into `mActors` ordered by `GetDrawOrder()`.
	/// Lower draw order actors are placed earlier.
	/// Precondition: `actor` must be non-null and allocated on heap.
	/// @note Queues insertion during actor updates; the update flag is not a thread synchronization mechanism.
	void Scene::AddActor(Common::IActor* actor)
	{
		if (mIsUpdatingActors)
			mPendingActors->PushBack(actor);
		else
		{
			if (!mActors->IsEmpty())
			{
				int	   drawOrder = actor->GetDrawOrder();
				auto   iter		 = mActors->Begin();
				size_t iterPos	 = 0;
				for (; iter != mActors->End(); ++iter)
				{
					if (*iter)
						if (drawOrder < (*iter)->GetDrawOrder())
							break;
					++iterPos;
				}
				mActors->Insert(iterPos, actor);
			}
			else
				mActors->PushBack(actor);
		}
	}

	/// @brief Processes scene-level events: applies pending additions and removes dead actors.
	/// Typical call site: once per frame after updates.
	void Scene::ProcessEvent()
	{
		AddPendingActors();
		ClearDeadActors();
	}

	/// @brief Deletes all actors (active and pending) and clears containers.
	/// Safe to call multiple times. Sets deleted pointer slots to `nullptr` before clearing.
	void Scene::DeleteAll()
	{
		ClearReloadedComponentSaves();
		// Actors in the scene list are also stored on their parents. Clear those
		// links first so ~ActorData does not delete a child the scene still owns.
		auto detachSceneOwnedChildren = [this](Common::FTDS::DynamicArray<Common::IActor*>* actors) {
			if (!actors)
				return;

			for (auto iter = actors->Begin(); iter != actors->End(); ++iter)
			{
				Common::IActor* actor = *iter;
				if (!actor || !actor->GetChildActors())
					continue;

				Common::FTDS::DynamicArray<Common::IActor*>* children = actor->GetChildActors();
				for (size_t i = children->GetSize(); 0 < i; --i)
				{
					Common::IActor* child = children->At(i - 1);
					if (mActors->Find(child) != -1 || mPendingActors->Find(child) != -1)
						children->Erase(i - 1);
				}
			}
		};
		detachSceneOwnedChildren(mActors);
		detachSceneOwnedChildren(mPendingActors);

		for (auto iter = mActors->Begin(); iter != mActors->End(); ++iter)
		{
			NotifyActorDestroyed(*iter);
			if (*iter)
			{
				delete (*iter);
				(*iter) = nullptr;
			}
		}

		for (auto iter = mPendingActors->Begin(); iter != mPendingActors->End(); ++iter)
		{
			NotifyActorDestroyed(*iter);
			delete (*iter);
			(*iter) = nullptr;
		}
		mActors->ReleaseStorageForShutdown();
		mPendingActors->ReleaseStorageForShutdown();
	}

	/// @brief Moves all pending actors into the active list.
	/// Clear the pending list only after transferring every actor.
	void Scene::AddPendingActors()
	{
		for (auto iter = mPendingActors->Begin(); iter != mPendingActors->End(); ++iter)
		{
			mActors->PushBack(*iter);
		}
		mPendingActors->Clear();
	}

	/// @brief Removes actors flagged as dead from the scene.
	/// Iterates through active actors and calls `RemoveActor()` for those reporting `IsDead()`.
	void Scene::ClearDeadActors()
	{
		for (auto iter = mActors->Begin(); iter != mActors->End(); ++iter)
		{
			if ((*iter)->IsDead())
				RemoveActor((*iter));
		}
	}

	/// @brief Removes and deletes an actor from either pending or active containers.
	/// @param actor Actor pointer to remove (owned by the scene).
	/// Behavior:
	/// - Searches and deletes from `mPendingActors` if present, then erases entry.
	/// - Searches and deletes from `mActors` if present, then erases entry.
	/// Postcondition: If found, actor memory is freed and removed from container.
	/// @note Invalidates references to the removed actor.
	bool Scene::RemoveActor(Common::IActor* actor)
	{
		if (!actor)
			return false;

		int pos = mPendingActors->Find(actor);
		if (pos != -1)
		{
			NotifyActorDestroyed(actor);
			delete mPendingActors->At(pos);
			mPendingActors->Erase(pos);
			return true;
		}

		pos = mActors->Find(actor);
		if (pos != -1)
		{
			NotifyActorDestroyed(actor);
			delete mActors->At(pos);
			mActors->Erase(pos);
			return true;
		}

		return false;
	}

	bool Scene::DetachActor(Common::IActor* actor)
	{
		if (!actor)
			return false;

		int pos = mPendingActors->Find(actor);
		if (pos != -1)
		{
			mPendingActors->Erase(pos);
			return true;
		}

		pos = mActors->Find(actor);
		if (pos != -1)
		{
			mActors->Erase(pos);
			return true;
		}

		return false;
	}
} // namespace Core

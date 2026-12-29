// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Manager/ObjectPoolManager.h"

#include <cstdint>
#include <cstdio>

#include "Actor/Actor.h"
#include "Actor/ActorData.h"
#include "Actor/IActor.h"
#include "Component/IComponent.h"
#include "Debugging/DebugMemAlloc.h"
#include "EventSystem/EventType.h"
#include "FTDS/Dynamic/DynamicArray.h"
#include "FTDS/Dynamic/LinkedStack.h"
#include "FTDS/Static/FTString.h"
#include "FTDS/Static/HashMap.h"
#include "FTMath.h"
#include "Manager/EventManager.h"
#include "Manager/ResourceManager.h"
#include "Manager/SceneManager.h"
#include "ResourceSystem/FTPremade.h"
#include "Scene/Scene.h"

#ifdef FOXTROT_EDITOR
#include "FileSystem/DLLPath.h"
#include <Windows.h>
#endif

namespace
{
	uint64_t ActorPoolKey(Common::IActor* actor)
	{
		return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(actor));
	}

	Core::Scene* EditorPlayScene()
	{
#ifdef FOXTROT_EDITOR
		using GetEditorSceneFn = Core::Scene* (*)();
		static GetEditorSceneFn getScene = nullptr;
		if (!getScene)
		{
			HMODULE editor = GetModuleHandleA(Common::DLLPath::EDITOR);
			if (!editor)
				return nullptr;

			getScene = reinterpret_cast<GetEditorSceneFn>(GetProcAddress(editor, "GetEditorScene"));
			if (!getScene)
				return nullptr;
		}
		return getScene();
#else
		return nullptr;
#endif
	}

	void DetachActorFromScenes(Common::IActor* actor)
	{
		if (!actor)
			return;

		if (Core::Scene* scene = Core::SceneManager::GetInstance()->GetCurrentScene())
			scene->DetachActor(actor);
		if (Core::Scene* editorScene = EditorPlayScene())
			editorScene->DetachActor(actor);
	}

	void InvokeSetupOnComponents(Common::IActor* actor)
	{
		if (!actor)
			return;

		Common::FTDS::DynamicArray<Common::IComponent*>* components = actor->GetComponents();
		if (!components)
			return;

		for (auto iter = components->Begin(); iter != components->End(); ++iter)
		{
			Common::IComponent* component = *iter;
			if (!component)
				continue;

			component->Setup();
		}
	}

	void ParkActorForPool(Common::IActor* actor)
	{
		if (!actor)
			return;

		actor->SetIsActive(false);
		actor->SetState(Common::ActorState::ALIVE);

		if (Common::IActor* parent = actor->GetParent())
		{
			parent->RemoveChild(actor);
			actor->SetParent(nullptr);
		}
	}

	void ReactivatePooledActor(Common::IActor* actor, const Math::FTVector3* pos)
	{
		if (!actor)
			return;

		actor->SetIsActive(true);
		actor->SetState(Common::ActorState::ALIVE);
		if (pos && actor->GetTransform())
			actor->GetTransform()->SetWorldPosition(*pos);

		InvokeSetupOnComponents(actor);
	}

} // namespace

namespace Core
{
	struct PooledActorEntry
	{
		Common::FTDS::String premadeKey;
	};

	struct PremadeActorPool
	{
		Common::FTDS::LinkedStack<Actor*>* idle = nullptr;

		PremadeActorPool()
			: idle(DBG_NEW Common::FTDS::LinkedStack<Actor*>())
		{
		}

		~PremadeActorPool()
		{
			delete idle;
			idle = nullptr;
		}
	};
} // namespace Core

namespace Core
{
	ObjectPoolManager::ObjectPoolManager()
		: mPools(DBG_NEW Common::FTDS::HashMap<Common::FTDS::String, PremadeActorPool*>(16))
		, mRegistry(DBG_NEW Common::FTDS::HashMap<uint64_t, PooledActorEntry*>(32))
	{
	}

	ObjectPoolManager::~ObjectPoolManager()
	{
		DestroyAllPooledActors();

		if (mPools)
		{
			mPools->IterateAllNodes([](Common::FTDS::Record<Common::FTDS::String, PremadeActorPool*>* record) {
				if (record)
					delete record->Value();
			});
			delete mPools;
			mPools = nullptr;
		}

		delete mRegistry;
		mRegistry = nullptr;
	}

	PremadeActorPool* ObjectPoolManager::GetOrCreatePool(const char* premadeKey)
	{
		if (!premadeKey || !mPools)
			return nullptr;

		if (Common::FTDS::Record<Common::FTDS::String, PremadeActorPool*>* existing = mPools->At(premadeKey))
			return existing->Value();

		PremadeActorPool* pool = DBG_NEW PremadeActorPool();
		mPools->Insert(premadeKey, pool);
		return pool;
	}

	void ObjectPoolManager::RegisterPooledActor(Actor* actor, const char* premadeKey)
	{
		if (!actor || !premadeKey || !mRegistry)
			return;

		PooledActorEntry* entry	 = DBG_NEW PooledActorEntry();
		entry->premadeKey.Assign(premadeKey);
		mRegistry->Insert(ActorPoolKey(actor), entry);
	}

	Core::Actor* ObjectPoolManager::CreatePooledInstance(const char* premadeKey)
	{
		FTPremade* premade = ResourceManager::GetInstance()->GetPremade(premadeKey);
		if (!premade || !premade->GetOrigin())
		{
			printf("ERROR : ObjectPoolManager::Spawn() -> Premade not loaded, %s\n", premadeKey);
			return nullptr;
		}

		Actor* created = DBG_NEW Actor(premade, Common::ChunkKey::ID::CLONE);
		RegisterPooledActor(created, premadeKey);
		return created;
	}

	void ObjectPoolManager::ScheduleCreateActor(Common::IActor* actor)
	{
		FTEvent addedEvent	 = {};
		addedEvent.incident	 = EVENT_TYPE::CREATE_ACTOR;
		addedEvent.eventData = actor;
		EventManager::GetInstance()->AddEvent(addedEvent);
	}

	Common::IActor* ObjectPoolManager::Spawn(const char* premadeKey)
	{
		return Spawn(premadeKey, Math::FTVector3(0.0f, 0.0f, 0.0f));
	}

	Common::IActor* ObjectPoolManager::Spawn(const char* premadeKey, Math::FTVector3 pos)
	{
		if (!premadeKey)
			return nullptr;

		PremadeActorPool* pool = GetOrCreatePool(premadeKey);
		if (!pool || !pool->idle)
			return nullptr;

		Actor* actor = nullptr;
		if (!pool->idle->IsEmpty())
		{
			actor = pool->idle->Peek();
			pool->idle->Pop();
		}
		else
			actor = CreatePooledInstance(premadeKey);

		if (!actor)
			return nullptr;

		ReactivatePooledActor(actor, &pos);
		ScheduleCreateActor(actor);
		return actor;
	}

	bool ObjectPoolManager::Release(Common::IActor* actor)
	{
		if (!actor || !mRegistry)
			return false;

		Common::FTDS::Record<uint64_t, PooledActorEntry*>* record = mRegistry->At(ActorPoolKey(actor));
		if (!record || !record->Value())
			return false;

		const char* premadeKey = record->Value()->premadeKey.C_Str();
		PremadeActorPool* pool = GetOrCreatePool(premadeKey);
		if (!pool || !pool->idle)
			return false;

		DetachActorFromScenes(actor);
		ParkActorForPool(actor);
		pool->idle->Push(static_cast<Actor*>(actor));
		return true;
	}

	void ObjectPoolManager::DestroyAllPooledActors()
	{
		if (!mRegistry)
			return;

		mRegistry->IterateAllNodes([](Common::FTDS::Record<uint64_t, PooledActorEntry*>* record) {
			if (!record)
				return;

			Actor* actor = reinterpret_cast<Actor*>(static_cast<uintptr_t>(record->Key()));
			DetachActorFromScenes(actor);
			delete actor;
			delete record->Value();
			record->Value() = nullptr;
		});

		mRegistry->Clear();

		if (mPools)
		{
			mPools->IterateAllNodes([](Common::FTDS::Record<Common::FTDS::String, PremadeActorPool*>* record) {
				if (!record || !record->Value() || !record->Value()->idle)
					return;

				while (!record->Value()->idle->IsEmpty())
					record->Value()->idle->Pop();
			});
		}
	}
} // namespace Core
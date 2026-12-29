/*
 * Project: Foxtrot Engine
 * Author: Unattributed
 * Last Updated: 2026-12-29T12:46:31.9145857+09:00
 */
// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "FileSystem/ChunkLoader.h"

#include <fstream>
#include <filesystem>
#include <string>
#include <vector>

#include "FileSystem/FileIOHelper.h"
#include "Debugging/DebugFuncs.h"
#include "Manager/SceneManager.h"
#include "Scene/Scene.h"
#include "FTDS/Static/HashMap.h"
#include "Actor/Actor.h"
#include "Manager/PluginManager.h"
#include "Manager/TagManager.h"
#include "FTDS/Static/FTString.h"

namespace Core
{
	namespace
	{
		int gChunkLoadLockDepth = 0;
	}

	bool IsChunkLoadInProgress()
	{
		return 0 < gChunkLoadLockDepth;
	}

	void NotifyChunkLoadLocked()
	{
		++gChunkLoadLockDepth;
	}

	void NotifyChunkLoadUnlocked()
	{
		if (0 < gChunkLoadLockDepth)
			--gChunkLoadLockDepth;
	}

	/// @brief Serializes the current scene and resources to the selected .chunk file.
	/// @param chunkPath Path to the .chunk file.
	void ChunkLoader::SaveChunk(const char* chunkPath)
	{
		::std::ofstream ofs(chunkPath);
		SaveActorsData(ofs);
		SaveChunkData(ofs);
	}

	/// @brief Restores the scene and its resources from a .chunk file.
	/// @param chunkPath Path to the .chunk file.
	void ChunkLoader::LoadChunk(const char* chunkPath)
	{
		// Binary mode preserves seek offsets for both LF and CRLF files.
		::std::ifstream ifs(chunkPath, std::ios::binary);
		if (!ifs)
			return;

		Lock();
		struct LoadGuard
		{
			ChunkLoader& Loader;
			~LoadGuard() { Loader.Unlock(); }
		} guard{ *this };
		const Common::FileIOHelper::BufferedLoadScope loadScope(ifs);

		if (Common::FTDS::HashMap<Common::FTDS::String, Common::IPlugin*>* plugins = GetAvailablePlugins())
		{
			for (auto it = plugins->Begin(); it != plugins->End(); ++it)
			{
				if (!*it || !(*it)->Value())
					continue;
				(*it)->Value()->ClearRegisteredComponents();
			}
		}

		LoadChunkData(ifs);

		// The editor writes Resource Data before Actor Data. Legacy runtime chunks
		// put resources last. Core currently skips resources in either ordering.
		const auto nextPack = ifs.tellg();
		std::string header;
		std::getline(ifs, header);
		ifs.clear();
		ifs.seekg(nextPack);
		if (header.substr(0, header.find('<')) == ChunkKey::RES_DATA)
		{
			Common::FTDS::String resources(ChunkKey::RES_DATA);
			Common::FileIOHelper::BeginDataPackLoad(ifs, resources);
			Common::FileIOHelper::DiscardOpenBufferedPackNamed(ifs, resources);
		}
		LoadActorsData(ifs);
	}

	/// @brief Pauses game updates while chunk state is being changed.
	void ChunkLoader::Lock()
	{
		NotifyChunkLoadLocked();
		mCurrentChunkData->IsLoading = true;
	}

	/// @brief Resumes game updates after chunk processing completes.
	void ChunkLoader::Unlock()
	{
		mCurrentChunkData->IsLoading = false;
		NotifyChunkLoadUnlocked();
	}

	/// @brief Creates a temporary copy of a chunk so the source remains available during loading.
	/// @param copiedPathOut Receives the path of the temporary chunk copy.
	/// @param chunkPath Path to the .chunk file.
	void ChunkLoader::CopyChunk(Common::FTDS::String& copiedPathOut, const char* chunkPath)
	{
		// Get the original file name.
		Common::FTDS::String path = chunkPath;

		// Get the copied file name.
		Common::FTDS::String copiedPath;
		path.ExtractUntilLast(copiedPath, "\\");
		copiedPath.Append("\\");

		// Get the full copied file path.
		Common::FTDS::String copiedName = Common::ExtractFileName(path.C_Str());
		copiedName.ExtractUntilFirst(copiedName, ".");
		copiedName.Append(" Copy.chunk");
		copiedPath.Append(copiedName);

		std::filesystem::path copied = copiedPath.C_Str();

		// Copy the selected .chunk file to load into the game.
		std::filesystem::copy_file(
			std::filesystem::path(path.C_Str()),
			copied,
			std::filesystem::copy_options::overwrite_existing);

		// Assign the copied file name as current.
		mCurrentChunkData->Path.Assign(path);
		copiedPathOut.Assign(copiedPath);
	}

	/// @brief Removes the temporary chunk copy created for loading.
	void ChunkLoader::DeleteCopiedChunk()
	{
		// Get the copied file name.
		Common::FTDS::String copiedPath;
		mCurrentChunkData->Path.ExtractUntilLast(copiedPath, "\\");
		copiedPath.Append("\\");

		// Get the full copied file path.
		Common::FTDS::String copiedName = Common::ExtractFileName(mCurrentChunkData->Path.C_Str());
		copiedName.ExtractUntilFirst(copiedName, ".");
		copiedName.Append(" Copy.chunk");
		copiedPath.Append(copiedName);

		if (!copiedPath.IsEmpty())
			std::filesystem::remove(copiedPath.C_Str());
		else
			Common::Debug::LogError(__LINE__, __FILE__, "Failed to remove copied file: path is empty.");
	}

	/// @brief Tests the loading chunk condition for the current object.
	/// @return True if the operation succeeds or the tested condition holds; otherwise false.
	const bool ChunkLoader::IsLoadingChunk() const
	{
		return mCurrentChunkData->IsLoading;
	}

	/// @brief Returns the max actor id used by this chunk loader.
	/// @return Current max actor id.
	const int ChunkLoader::GetMaxActorID() const
	{
		return mCurrentChunkData->MaxActorID;
	}

	/// @brief Advances the actor identifier counter used during chunk loading.
	void ChunkLoader::AddMaxActorID()
	{
		++mCurrentChunkData->MaxActorID;
	}

	/// @brief Resets the actor identifier counter before rebuilding scene content.
	void ChunkLoader::ResetMaxActorID()
	{
		mCurrentChunkData->MaxActorID = 0;
	}

	/// @brief Writes actor properties and components for the current scene.
	/// @param ofs Output stream receiving the serialized data.
	void ChunkLoader::SaveActorsData(std::ofstream& ofs)
	{
		Scene* scene = SceneManager::GetInstance()->GetCurrentScene();
		Common::FileIOHelper::BeginDataPackSave(ofs, ChunkKey::ACTOR_DATA);
		for (auto iter = scene->Actors()->Begin(); iter != scene->Actors()->End(); ++iter)
		{
			Common::FileIOHelper::BeginDataPackSave(ofs, (*iter)->GetNameRef());
			(*iter)->SaveComponents(ofs);
			(*iter)->SaveProperties(ofs);
		}
	}

	/// @brief Creates or restores actors from the property sections of the chunk.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	void ChunkLoader::LoadActorsData(std::ifstream& ifs)
	{
		Scene*									  scene = SceneManager::GetInstance()->GetCurrentScene();
		Common::FTDS::String actorDataKey(ChunkKey::ACTOR_DATA);
		Common::FileIOHelper::BeginDataPackLoad(ifs, actorDataKey);
		std::vector<Actor*> actorBuf;

		Common::FTDS::DynamicArray<Common::FTDS::String> names;
		Common::FileIOHelper::CopyChildDataPackNames(ifs, names);
		for (size_t i = 0; i < names.GetSize(); ++i)
		{
			Common::FileIOHelper::BeginDataPackLoad(ifs, names.At(i));
			Actor* actor = DBG_NEW Actor(Common::ChunkKey::ID::INVALID);
			actor->LoadProperties(ifs);
			actor->LoadComponents(ifs);
			scene->AddActor(actor);

			AddMaxActorID();
		}

		Common::FTDS::HashMap<int, Common::IActor*> actorWithIDs;
		actorWithIDs.Reserve(scene->GetActors()->GetSize());

		scene->Actors()->IterateArray([&](Common::IActor* actor) {
			actorWithIDs.Insert(actor->GetID(), actor);
		});

		struct HierarchyLink
		{
			Common::IActor*				  Element = nullptr;
			Common::IActor*				  Parent  = nullptr;
			std::vector<Common::IActor*> Children;
		};
		std::vector<HierarchyLink> links;
		links.reserve(scene->Actors()->GetSize());

		for (auto iter = scene->Actors()->Begin(); iter != scene->Actors()->End(); ++iter)
		{
			Common::IActor* element = *iter;
			if (!element)
				continue;

			HierarchyLink link;
			link.Element = element;

			if (Common::IActor* placeholder = element->GetParent())
			{
				Common::FTDS::Record<int, Common::IActor*>* record = actorWithIDs.At(placeholder->GetID());
				link.Parent = record ? record->Value() : nullptr;
				if (placeholder->GetChildActors())
					placeholder->GetChildActors()->Clear();
				element->SetParent(nullptr);
				delete placeholder;
			}

			Common::FTDS::DynamicArray<Common::IActor*>* storedChildren = element->GetChildActors();
			if (storedChildren && 0 < storedChildren->GetSize())
			{
				for (size_t childIndex = 0; childIndex < storedChildren->GetSize(); ++childIndex)
				{
					Common::IActor* placeholder = storedChildren->At(childIndex);
					if (!placeholder)
						continue;

					Common::FTDS::Record<int, Common::IActor*>* record = actorWithIDs.At(placeholder->GetID());
					if (record && record->Value())
						link.Children.push_back(record->Value());
					if (placeholder->GetChildActors())
						placeholder->GetChildActors()->Clear();
					delete placeholder;
				}
				storedChildren->Clear();
			}

			links.push_back(std::move(link));
		}

		for (HierarchyLink& link : links)
		{
			if (link.Parent)
				link.Element->SetParent(link.Parent);
			for (Common::IActor* child : link.Children)
				link.Element->AddChild(child);
		}
	}

	/// @brief Restores component sections after actor properties have been loaded.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	void ChunkLoader::LoadActorComponents(::std::ifstream& ifs)
	{
		std::pair<size_t, Common::FTDS::String>&& pack	= Common::FileIOHelper::BeginDataPackLoad(ifs, ChunkKey::ACTOR_COMP);
		Scene*									  scene = SceneManager::GetInstance()->GetCurrentScene();
		for (auto iter = scene->Actors()->Begin(); iter != scene->Actors()->End(); ++iter)
		{
			Common::FileIOHelper::BeginDataPackLoad(ifs, (*iter)->GetName());
			(*iter)->LoadComponents(ifs);
		}
	}

	// void ChunkLoader::LoadPlugins(std::ifstream& ifs)
	//{
	//	size_t count = Common::FileIOHelper::BeginDataPackLoad(ifs, Common::ChunkKey::Plugin::PLUGIN_DATA).first;

	//	for (size_t i = 0; i < count; ++i)
	//	{
	//		Common::FTDS::String name;
	//		Common::FileIOHelper::LoadBasicString(ifs, name);

	//		Common::IPlugin* plg = Core::PluginManager::GetInstance()->GetPlugin(name.C_Str());
	//		plg->LoadProperties(ifs);
	//	}
	//}

	/// @brief Writes the chunk-specific scene metadata to the output stream.
	/// @param out Receives the operation's output.
	void ChunkLoader::SaveChunkData(std::ofstream& out)
	{
		Scene* scene = SceneManager::GetInstance()->GetCurrentScene();
		Common::FileIOHelper::BeginDataPackSave(out, ChunkKey::CHUNK_DATA);
		Common::FileIOHelper::SaveInt(out, ChunkKey::ACTOR_COUNT, mCurrentChunkData->MaxActorID);
		TagManager::GetInstance()->SaveProperties(out);
		Common::FileIOHelper::EndDataPackSave(out, ChunkKey::CHUNK_DATA);
	}

	/// @brief Reads chunk-specific scene metadata from the input stream.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	void ChunkLoader::LoadChunkData(std::ifstream& ifs)
	{
		// Load number of Actors
		int maxActor = 0;
		Common::FTDS::String pack(ChunkKey::CHUNK_DATA);
		Common::FileIOHelper::BeginDataPackLoad(ifs, pack);
		Common::FileIOHelper::LoadInt(ifs, ChunkKey::ACTOR_COUNT, maxActor);
		TagManager::GetInstance()->LoadProperties(ifs);

		Scene* scene = SceneManager::GetInstance()->GetCurrentScene();
		scene->Actors()->Reserve(maxActor);
	}

	/// @brief Initializes chunk-loading state and actor identifier tracking.
	/// @note Initializes the :ChunkLoader base or delegates to its constructor.
	ChunkLoader::ChunkLoader()
		: mCurrentChunkData(DBG_NEW ChunkData) {
			/*mComponentLoadMap = {
				{ "AI", &Component::Load<AI> },
				{ "Animator", &Component::Load<Animator> },
				{ "BoxCollider2D", &Component::Load<BoxCollider2D> },
				{ "InputMove", &Component::Load<InputMove> },
				{ "Move", &Component::Load<Move> },
				{ "Rigidbody2D", &Component::Load<Rigidbody2D> },
				{ "SpriteRenderer", &Component::Load<SpriteRenderer> },
				{ "TileMap", &Component::Load<TileMapRenderer> },
				{ "TextRenderer", &Component::Load<TextRenderer> },
				{ "MeshRenderer", &Component::Load<MeshRenderer> },
				{ "SpineAnimator", &Component::Load<SpineAnimator> },

				{ "ButtonUI", &Component::Load<ButtonUI> },

				{ "Seek", &Component::Load<Seek> },
				{ "Flee", &Component::Load<Flee> },
			};*/

			// mComponentLoadMap.Reserve(25);
			// mComponentLoadMap.Insert("AI", &Component::Load<AI>);
			// mComponentLoadMap.Insert("Animator", &Component::Load<Animator>);
			// mComponentLoadMap.Insert("BoxCollider2D", &Component::Load<BoxCollider2D>);
			// mComponentLoadMap.Insert("CircleCollider2D", &Component::Load<CircleCollider2D>);
			// mComponentLoadMap.Insert("Rigidbody2D", &Component::Load<Rigidbody2D>);
			// mComponentLoadMap.Insert("SpriteRenderer", &Component::Load<SpriteRenderer>);
			// mComponentLoadMap.Insert("TileMap", &Component::Load<TileMapRenderer>);
			// mComponentLoadMap.Insert("TextRenderer", &Component::Load<TextRenderer>);
			// mComponentLoadMap.Insert("MeshRenderer", &Component::Load<MeshRenderer>);
			// mComponentLoadMap.Insert("SpineAnimator", &Component::Load<SpineAnimator>);
			// mComponentLoadMap.Insert("ButtonUI", &Component::Load<ButtonUI>);
			// mComponentLoadMap.Insert("Seek", &Component::Load<Seek>);
			// mComponentLoadMap.Insert("Flee", &Component::Load<Flee>);
		};

	/// @brief Releases the resources managed by this instance during destruction.
	ChunkLoader::~ChunkLoader()
	{
		DeleteCopiedChunk();
		delete mCurrentChunkData;
	}
} // namespace Core

// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Manager/TagManager.h"

#include <fstream>
#include <cstdio>

#include "FTDS/Dynamic/DynamicArray.h"
#include "FTDS/Static/HashMap.h"
#include "FTDS/Static/FTString.h"
#include "FTDS/Static/Record.h"
#include "FileSystem/FileIOHelper.h"
#include "FileSystem/IChunkLoader.h"
#include "Debugging/DebugMemAlloc.h"

#ifdef FOXTROT_EDITOR
#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>
#endif

namespace Core
{
	TagManager* TagManager::mInstance = nullptr;

	TagManager* TagManager::GetInstance()
	{
		if (!mInstance)
			mInstance = DBG_NEW TagManager();
		return mInstance;
	}

	void TagManager::Destroy()
	{
		if (mInstance)
		{
			delete mInstance;
			mInstance = nullptr;
		}
	}

	namespace
	{
		constexpr const char* DEFAULT_TAG_NAME = "Default";
	}

	// const method + HashMap* member: mTagMap is HashMap* const, not const HashMap* — no const_cast.
	size_t TagManager::TagMapSize() const
	{
		return mTagMap->GetSize();
	}

	void TagManager::CollectOrderedTagNames(Common::FTDS::DynamicArray<Common::FTDS::String>& out) const
	{
		out.Clear();
		const size_t count = TagMapSize();
		out.Reserve(count);
		for (size_t i = 0; i < count; ++i)
		{
			const char* name = FindTagNameForIndex(static_cast<int>(i));
			out.PushBack(name ? Common::FTDS::String(name) : Common::FTDS::String(DEFAULT_TAG_NAME));
		}
	}

	void TagManager::RebuildFromOrderedTagNames(const Common::FTDS::DynamicArray<Common::FTDS::String>& ordered)
	{
		ClearTags();
		for (size_t i = 0; i < ordered.GetSize(); ++i)
			RegisterTagAtIndex(ordered.At(i), static_cast<int>(i));
	}

	void TagManager::EnsureDefaultTag()
	{
		if (mTagMap->IsEmpty() || !mTagMap->At(DEFAULT_TAG_NAME))
			RegisterTagAtIndex(Common::FTDS::String(DEFAULT_TAG_NAME), 0);
	}

	void TagManager::ClearTags()
	{
		mTagMap->Clear();
		mTagMap->Reserve(16);
	}

	void TagManager::RegisterTagAtIndex(const Common::FTDS::String& tagName, int index)
	{
		if (index < 0)
			return;

		mTagMap->Insert(tagName, index);
	}

	// See TagMapSize: IterateAllNodes is non-const on HashMap but safe here without const_cast.
	const char* TagManager::FindTagNameForIndex(int tagIndex) const
	{
		if (tagIndex < 0 || static_cast<size_t>(tagIndex) >= TagMapSize())
			return nullptr;

		const char* found = nullptr;
		mTagMap->IterateAllNodes(
			[&](Common::FTDS::Record<Common::FTDS::String, int>* record) {
				if (record && record->Value() == tagIndex)
					found = record->Key().C_Str();
			});

		return found;
	}

	TagManager::TagManager()
		: mTagMap(DBG_NEW Common::FTDS::HashMap<Common::FTDS::String, int>(16))
#ifdef FOXTROT_EDITOR
		, mNewTagInput{}
#endif
	{
		ResetToDefaults();
	}

	TagManager::~TagManager()
	{
		delete mTagMap;
	}

	void TagManager::ResetToDefaults()
	{
		ClearTags();
		RegisterTagAtIndex(Common::FTDS::String(DEFAULT_TAG_NAME), 0);
	}

	int TagManager::HashTag(const char* tagName) const
	{
		if (!tagName)
			return -1;

		Common::FTDS::Record<Common::FTDS::String, int>* record = mTagMap->At(tagName);
		return record ? record->Value() : -1;
	}

	int TagManager::EnsureTag(const char* tagName)
	{
		if (!tagName || !tagName[0])
			return -1;

		const int existing = HashTag(tagName);
		if (0 <= existing)
			return existing;

		const int index = static_cast<int>(mTagMap->GetSize());
		RegisterTagAtIndex(Common::FTDS::String(tagName), index);
		return index;
	}

	bool TagManager::CompareTag(int actorTag, const char* tagName) const
	{
		const int idx = HashTag(tagName);
		return 0 <= idx && idx == actorTag;
	}

	const char* TagManager::GetTagName(int tagIndex) const
	{
		return FindTagNameForIndex(tagIndex);
	}

	size_t TagManager::GetTagCount() const
	{
		return TagMapSize();
	}

	void TagManager::SaveProperties(std::ofstream& ofs)
	{
		Common::FileIOHelper::BeginDataPackSave(ofs, ChunkKey::TAG_REGISTRY);

		const size_t count = TagMapSize();
		for (size_t i = 0; i < count; ++i)
		{
			const char* tagName = FindTagNameForIndex(static_cast<int>(i));
			Common::FTDS::String name = tagName ? tagName : DEFAULT_TAG_NAME;

			char keyBuf[32];
			std::snprintf(keyBuf, sizeof(keyBuf), "%zu", i);
			Common::FileIOHelper::SaveString(ofs, keyBuf, name);
		}

		Common::FileIOHelper::EndDataPackSave(ofs, ChunkKey::TAG_REGISTRY);
	}

	void TagManager::LoadProperties(std::ifstream& ifs)
	{
		Common::FTDS::String packKey(ChunkKey::TAG_REGISTRY);
		const std::pair<size_t, Common::FTDS::String> pack =
			Common::FileIOHelper::BeginDataPackLoad(ifs, packKey);

		EnsureDefaultTag();
		for (size_t i = 0; i < pack.first; ++i)
		{
			Common::FTDS::String tagName;
			char			   keyBuf[32];
			std::snprintf(keyBuf, sizeof(keyBuf), "%zu", i);
			Common::FileIOHelper::LoadBasicString(ifs, keyBuf, tagName);

			if (tagName.IsEmpty())
				continue;

			if (HashTag(tagName.C_Str()) < 0)
				RegisterTagAtIndex(tagName, static_cast<int>(TagMapSize()));
		}

		EnsureDefaultTag();
	}

	void TagManager::TryLoadProperties(std::ifstream& ifs)
	{
		const std::streampos pos = ifs.tellg();
		if (!ifs || pos == std::streampos(-1))
			return;

		Common::FTDS::String line;
		const bool			 read = Common::FileIOHelper::GetLine(ifs, line);
		ifs.clear();
		ifs.seekg(pos);

		if (!read || !line.Contains(ChunkKey::TAG_REGISTRY))
			return;

		LoadProperties(ifs);
	}

#ifdef FOXTROT_EDITOR
	namespace
	{
		TagManager::EditorRemapOnRemoveFn sRemapOnRemove = nullptr;
		TagManager::EditorRemapOnSwapFn	  sRemapOnSwap	 = nullptr;
	} // namespace

	void TagManager::SetEditorActorRemapCallbacks(EditorRemapOnRemoveFn onRemove, EditorRemapOnSwapFn onSwap)
	{
		sRemapOnRemove = onRemove;
		sRemapOnSwap   = onSwap;
	}

	bool TagManager::TryRemoveTagAtIndex(int tagIndex)
	{
		if (tagIndex <= 0 || static_cast<size_t>(tagIndex) >= TagMapSize())
			return false;

		const char* namePtr = FindTagNameForIndex(tagIndex);
		if (!namePtr)
			return false;

		// Copy before Erase; do not PopBack/Erase on DynamicArray<String> — PopBack assigns NULL
		// and String::operator=(const char*) calls StrLen on nullptr (FTString.h).
		Common::FTDS::String tagName(namePtr);
		mTagMap->Erase(tagName);

		mTagMap->IterateAllNodes([&](Common::FTDS::Record<Common::FTDS::String, int>* record) {
			if (record && tagIndex < record->Value())
				--record->Value();
		});

		if (sRemapOnRemove)
			sRemapOnRemove(tagIndex);
		return true;
	}

	bool TagManager::TryMoveTagOrder(int tagIndex, int direction)
	{
		if (direction != -1 && direction != 1)
			return false;

		const int partner = tagIndex + direction;
		if (tagIndex <= 0 || partner <= 0)
			return false;

		if (partner < 0 || static_cast<size_t>(partner) >= TagMapSize())
			return false;

		Common::FTDS::DynamicArray<Common::FTDS::String> ordered;
		CollectOrderedTagNames(ordered);

		const size_t a = static_cast<size_t>(tagIndex);
		const size_t b = static_cast<size_t>(partner);
		const Common::FTDS::String temp = ordered.At(a);
		ordered.At(a)					= ordered.At(b);
		ordered.At(b)					= temp;

		RebuildFromOrderedTagNames(ordered);
		if (sRemapOnSwap)
			sRemapOnSwap(tagIndex, partner);
		return true;
	}

	bool TagManager::TryAddTag(const char* tagName)
	{
		if (!tagName || !tagName[0])
			return false;

		if (mTagMap->At(tagName))
			return false;

		const int index = static_cast<int>(mTagMap->GetSize());
		RegisterTagAtIndex(Common::FTDS::String(tagName), index);
		return true;
	}

	void TagManager::UpdateUI(bool* opened)
	{
		if (!ImGui::Begin("Tag Manager", opened))
		{
			ImGui::End();
			return;
		}

		ImGui::Text("Tag index -> name (0 = Default)");
		const size_t count = TagMapSize();

		for (size_t i = 0; i < count; ++i)
		{
			ImGui::PushID(static_cast<int>(i));
			const char* name = FindTagNameForIndex(static_cast<int>(i));

			ImGui::AlignTextToFramePadding();
			ImGui::Text("%zu: %s", i, name ? name : "(missing)");

			if (0 < i)
			{
				const bool canMoveDown = i + 1 < count;

				ImGui::SameLine();
				if (ImGui::ArrowButton("##up", ImGuiDir_Up))
					TryMoveTagOrder(static_cast<int>(i), -1);

				ImGui::SameLine();
				if (ImGui::ArrowButton("##down", ImGuiDir_Down) && canMoveDown)
					TryMoveTagOrder(static_cast<int>(i), 1);

				ImGui::SameLine();
				if (ImGui::SmallButton("Remove"))
					TryRemoveTagAtIndex(static_cast<int>(i));
			}

			ImGui::PopID();
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::Text("New tag");
		ImGui::SetNextItemWidth(-FLT_MIN);
		ImGui::InputText("##NewTagInput", mNewTagInput, sizeof(mNewTagInput));
		if (ImGui::Button("Add tag", ImVec2(-FLT_MIN, 0.0f)))
		{
			if (!TryAddTag(mNewTagInput))
				ImGui::OpenPopup("TagAddFailed");
			else
				mNewTagInput[0] = '\0';
		}

		if (ImGui::BeginPopupModal("TagAddFailed", nullptr, ImGuiWindowFlags_AlwaysAutoResize))
		{
			ImGui::Text("Could not add tag (empty or duplicate name).");
			if (ImGui::Button("OK"))
				ImGui::CloseCurrentPopup();
			ImGui::EndPopup();
		}

		ImGui::End();
	}
#endif
} // namespace Core
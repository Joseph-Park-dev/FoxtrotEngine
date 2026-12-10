// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Maps tag names to integer indices for actors. Serialized per .chunk before actors load.
/// </summary>

#pragma once

#include "Plugin/CoreExports.h"
#include <iosfwd>

namespace Common::FTDS
{
	class String;
	template <typename TYPE>
	class DynamicArray;
	template <typename KEY, typename VALUE>
	class HashMap;
} // namespace Common::FTDS

namespace Core
{
	class TagManager
	{
	public:
		CORE_API static TagManager* GetInstance();
		CORE_API static void		Destroy();

	public:
		/// @brief Returns the tag index for a name, or -1 when the name is not registered.
		CORE_API int HashTag(const char* tagName) const;

		/// @brief Returns the tag index for a name, registering it when missing.
		CORE_API int EnsureTag(const char* tagName);

		/// @brief Tests whether an actor tag index matches the named tag.
		CORE_API bool CompareTag(int actorTag, const char* tagName) const;

		/// @brief Returns the display name for a tag index, or nullptr when out of range.
		CORE_API const char* GetTagName(int tagIndex) const;

		/// @brief Returns how many tags are registered (indices are 0 .. count-1).
		CORE_API size_t GetTagCount() const;

		/// @brief Restores the registry to a single "Default" tag at index 0.
		CORE_API void ResetToDefaults();

		/// @brief Writes registered tag names to the chunk stream (strings only).
		CORE_API void SaveProperties(std::ofstream& ofs);

		/// @brief Merges tag names from the chunk stream; new names append without clearing the registry.
		CORE_API void LoadProperties(std::ifstream& ifs);

		/// @brief Loads tag data when the stream contains a tag registry pack; otherwise leaves defaults.
		CORE_API void TryLoadProperties(std::ifstream& ifs);

#ifdef FOXTROT_EDITOR
		/// @brief Adds a tag when the name is unique; returns false on duplicate or invalid input.
		CORE_API bool TryAddTag(const char* tagName);

		/// @brief Removes a tag by index and compacts indices; Default (0) cannot be removed.
		CORE_API bool TryRemoveTagAtIndex(int tagIndex);

		/// @brief Swaps order with the neighbor tag; direction -1 up, +1 down.
		CORE_API bool TryMoveTagOrder(int tagIndex, int direction);

		/// @brief Editor window for listing and adding project tags.
		CORE_API void UpdateUI(bool* opened);

		using EditorRemapOnRemoveFn = void (*)(int removedIndex);
		using EditorRemapOnSwapFn	= void (*)(int indexA, int indexB);
		CORE_API static void SetEditorActorRemapCallbacks(EditorRemapOnRemoveFn onRemove, EditorRemapOnSwapFn onSwap);
#endif

	private:
		TagManager();
		~TagManager();

		static TagManager* mInstance;

		void		ClearTags();
		void		RegisterTagAtIndex(const Common::FTDS::String& tagName, int index);
		void		EnsureDefaultTag();
		const char* FindTagNameForIndex(int tagIndex) const;
		size_t		TagMapSize() const;
		void		CollectOrderedTagNames(Common::FTDS::DynamicArray<Common::FTDS::String>& out) const;
		void		RebuildFromOrderedTagNames(const Common::FTDS::DynamicArray<Common::FTDS::String>& ordered);

		Common::FTDS::HashMap<Common::FTDS::String, int>* mTagMap;
#ifdef FOXTROT_EDITOR
		char mNewTagInput[64];
#endif
	};
} // namespace Core
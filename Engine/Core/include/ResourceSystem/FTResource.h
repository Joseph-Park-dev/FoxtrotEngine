// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
#pragma once

#include <iosfwd>

#include "Debugging/DebugMemAlloc.h"
#include "Foxtrot/Core/CoreApi.h"
#include "FTDS/Static/FTString.h"
#include "FileSystem/FileIOHelper.h"

namespace Common
{
	/// @brief String literal keys used for saving resource properties.
	namespace ChunkKey
	{
		namespace FTResource
		{
			constexpr const char* FILE_NAME		= "FileName";
			constexpr const char* RELATIVE_PATH = "Path";
		} // namespace FTResource
	} // namespace ChunkKey

	struct ResourceData
	{
		Common::FTDS::String* FileName;
		Common::FTDS::String* Path;

		/// @brief Serializes this object's persistent properties to a .chunk stream.
		/// @param ofs Output stream receiving the serialized data.
		/// @note Writes to the supplied stream at its current position.
		void SaveProperties(std::ofstream& ofs)
		{
			FileIOHelper::SaveString(ofs, ChunkKey::FTResource::FILE_NAME, FileName);
			FileIOHelper::SaveString(ofs, ChunkKey::FTResource::RELATIVE_PATH, Path);
		}

		/// @brief Restores this object's persistent properties from a .chunk stream.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @note Advances the stream position and updates the destination state.
		void LoadProperties(std::ifstream& ifs)
		{
			FileIOHelper::LoadBasicString(ifs, *Path);
			FileIOHelper::LoadBasicString(ifs, *FileName);
		}

#ifdef FOXTROT_EDITOR
		int RefCount;
#endif // FOXTROT_EDITOR
	};

	struct FTResourceDef
	{
		const char* FileName;
		const char* Path;
		int			RefCount = 0;
	};

	/// @brief Foundation resource base: chunk identity, paths, and default metadata I/O.
	/// Plugin and Renderer API resource types extend this type (single public inheritance line).
	class FT_CORE_API FTResource
	{
		/////////////////
		/// Chunk I/O ///
		/////////////////
	public:
		/// @brief Saves resource properties into a file.
		/// @param ofs This should either be a stream to a .chunk file, or to a dedicated resource file
		/// like FTSpriteAnimation, FTPremade, etc.
		/// @note Writes to the supplied stream at its current position.
		virtual void SaveProperties(std::ofstream& ofs);

		/// @brief Loads resource properties into an instance.
		/// @param ifs This should either be a stream from a .chunk file, or from a dedicated resource file
		/// like FTSpriteAnimation, FTPremade, etc.
		/// @note Advances the stream position and updates the destination state.
		virtual void LoadProperties(std::ifstream& ifs);

		////////////////////////////
		/// Accessors / Mutators ///
		////////////////////////////
	public:
		/// @brief Returns the file name used by this resource.
		/// @return Borrowed access to the file name.
		virtual Common::FTDS::String* GetFileName();

		/// @brief Returns the relative path used by this resource.
		/// @return Borrowed access to the relative path.
		virtual Common::FTDS::String* GetRelativePath();

		/// @brief Updates the file name used by subsequent operations.
		/// @param val Replacement file name.
		virtual void SetFileName(Common::FTDS::String& val);

		/// @brief Updates the relative path used by subsequent operations.
		/// @param val Replacement relative path.
		virtual void SetRelativePath(Common::FTDS::String& val);

#ifdef FOXTROT_EDITOR
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		virtual void UpdateUI() {}

		/// @brief Tests whether the resource metadata records any active references.
		/// @return True when the resource metadata records any active references; otherwise false.
		bool IsReferenced() const;

		/// @brief Increments the resource metadata's reference count when metadata exists.
		virtual void AddRefCount();

		/// @brief Decrements the resource metadata's reference count when metadata exists.
		virtual void SubtractRefCount();
#endif

		///////////////////////////////////
		/// Const/Destructors & Copying ///
		///////////////////////////////////
	public:
		/// @brief Initializes resource metadata, filename, and path storage.
		FTResource();

		/// @brief Initializes resource metadata, filename, and path storage.
		/// @param resDef Resource definition containing the filename and source path.
		explicit FTResource(FTResourceDef& resDef);

		/// @brief Releases the resources managed by this instance during destruction.
		virtual ~FTResource();

	protected:
		ResourceData* mMetaData;
	};
} // namespace Common
// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Defines helper functionalities to save/load values to/from a
/// .Chunk file.
/// </summary>

#pragma once
#include "Foxtrot/Core/CoreApi.h"
#include <iosfwd>
#include <list>
#include <fstream>

#include "../TemplateFunctions.h"
#include "NullKeys.h"
#include "../FTDS/Static/FTString.h"
#include <FTMath.h>

namespace Common
{
	class FileIOHelper
	{
	public:
		/// @brief Reads the opening .chunk data-pack marker and determines its key and entry count.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @return Pair containing the entry count and parsed data-pack key.
		FT_CORE_API static std::pair<size_t, Common::FTDS::String> BeginDataPackLoad(std::ifstream& ifs);
		/// @brief Reads the next pack header from the stream and checks its name.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @param dataPackKey Pack name expected on the next header.
		/// @return Pair containing the entry count and parsed data-pack key.
		/// @note Leaves the stream on the first entry. const char* keys, including ChunkKey constants, stay on this path.
		FT_CORE_API static std::pair<size_t, Common::FTDS::String> BeginDataPackLoad(std::ifstream& ifs, const char* dataPackKey);
		/// @brief Reads the next pack header from the stream and checks its name.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @param dataPackKey Temporary pack name.
		/// @return Pair containing the entry count and parsed data-pack key.
		/// @note String temporaries stay on the stream so existing GetName() calls keep today's read position.
		FT_CORE_API static std::pair<size_t, Common::FTDS::String> BeginDataPackLoad(std::ifstream& ifs, Common::FTDS::String&& dataPackKey);
		/// @brief Opens the named pack and buffers its direct entries for keyed reads.
		/// @param ifs Input stream that owns the pack. Pack state is stored under this stream's address.
		/// @param dataPackKey Pack name. Pass a String lvalue. A root call reads the next header and checks this name.
		/// @return Pair containing the direct entry count and parsed pack name.
		/// @note A nested header counts as one direct entry and is stored with its descendants. A nested call consumes the first unconsumed direct child pack with this name. The stream is left on the following header. The pack pops when every direct entry has been consumed.
		FT_CORE_API static std::pair<size_t, Common::FTDS::String> BeginDataPackLoad(std::ifstream& ifs, const Common::FTDS::String& dataPackKey);

		/// @brief Reads the next serialized int value and stores it in the output argument.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @param intVal Integer value read, written, or edited.
		/// @note Advances the stream position and updates the destination state.
		FT_CORE_API static void LoadInt(std::ifstream& ifs, int& intVal);
		/// @brief Reads the next serialized unsigned int value and stores it in the output argument.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @param intVal Integer value read, written, or edited.
		/// @note Advances the stream position and updates the destination state.
		FT_CORE_API static void LoadUnsignedInt(std::ifstream& ifs, unsigned int& intVal);
		/// @brief Reads the next serialized size value and stores it in the output argument.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @param sizeVal Size value read or written.
		/// @note Advances the stream position and updates the destination state.
		FT_CORE_API static void LoadSize(std::ifstream& ifs, size_t& sizeVal);
		/// @brief Reads the next serialized float value and stores it in the output argument.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @param floatVal Floating-point value read, written, or edited.
		/// @note Advances the stream position and updates the destination state.
		FT_CORE_API static void LoadFloat(std::ifstream& ifs, float& floatVal);
		/// @brief Reads the next serialized bool value and stores it in the output argument.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @param boolVal Boolean value to serialize or convert.
		/// @note Advances the stream position and updates the destination state.
		FT_CORE_API static void LoadBool(std::ifstream& ifs, bool& boolVal);
		/// @brief Reads the next serialized basic string value and stores it in the output argument.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @param strVal String value read or written.
		/// @note Advances the stream position and updates the destination state.
		FT_CORE_API static void LoadBasicString(std::ifstream& ifs, Common::FTDS::String& strVal);

		/// @brief Reads the next serialized vector2 value and stores it in the output argument.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @param vec2 Two-dimensional vector read or written.
		/// @note Advances the stream position and updates the destination state.
		FT_CORE_API static void LoadVector2(std::ifstream& ifs, Math::FTVector2& vec2);
		/// @brief Reads the next serialized vector3 value and stores it in the output argument.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @param vec3 Three-dimensional vector read or written.
		/// @note Advances the stream position and updates the destination state.
		FT_CORE_API static void LoadVector3(std::ifstream& ifs, Math::FTVector3& vec3);
		/// @brief Reads the next serialized vector4 value and stores it in the output argument.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @param vec4 Four-dimensional vector read or written.
		/// @note Advances the stream position and updates the destination state.
		FT_CORE_API static void LoadVector4(std::ifstream& ifs, Math::FTVector4& vec4);

		/// @brief Reads the first unconsumed direct int field with this key.
		/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
		/// @param key Field key written by the matching Save call.
		/// @param intVal Receives the parsed value when the key and [int] type match. Unchanged when they do not.
		FT_CORE_API static void LoadInt(std::ifstream& ifs, const Common::FTDS::String& key, int& intVal);
		/// @brief Reads the first unconsumed direct unsigned int field with this key.
		/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
		/// @param key Field key written by the matching Save call.
		/// @param intVal Receives the parsed value when the key and [unsigned int] type match. Unchanged when they do not.
		FT_CORE_API static void LoadUnsignedInt(std::ifstream& ifs, const Common::FTDS::String& key, unsigned int& intVal);
		/// @brief Reads the first unconsumed direct size field with this key.
		/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
		/// @param key Field key written by the matching Save call.
		/// @param sizeVal Receives the parsed value when the key and [size] type match. Unchanged when they do not.
		FT_CORE_API static void LoadSize(std::ifstream& ifs, const Common::FTDS::String& key, size_t& sizeVal);
		/// @brief Reads the first unconsumed direct float field with this key.
		/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
		/// @param key Field key written by the matching Save call.
		/// @param floatVal Receives the parsed value when the key and [float] type match. Unchanged when they do not.
		FT_CORE_API static void LoadFloat(std::ifstream& ifs, const Common::FTDS::String& key, float& floatVal);
		/// @brief Reads the first unconsumed direct bool field with this key.
		/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
		/// @param key Field key written by the matching Save call.
		/// @param boolVal Receives the parsed value when the key and [bool] type match. Unchanged when they do not.
		FT_CORE_API static void LoadBool(std::ifstream& ifs, const Common::FTDS::String& key, bool& boolVal);
		/// @brief Reads the first unconsumed direct string field with this key.
		/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
		/// @param key Field key written by the matching Save call.
		/// @param strVal Receives the parsed value when the key and [string] type match. Unchanged when they do not.
		FT_CORE_API static void LoadBasicString(std::ifstream& ifs, const Common::FTDS::String& key, Common::FTDS::String& strVal);
		/// @brief Reads the first unconsumed direct vector2 field with this key.
		/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
		/// @param key Field key written by the matching Save call.
		/// @param vec2 Receives the parsed value when the key and [Vector2] type match. Unchanged when they do not.
		FT_CORE_API static void LoadVector2(std::ifstream& ifs, const Common::FTDS::String& key, Math::FTVector2& vec2);
		/// @brief Reads the first unconsumed direct vector3 field with this key.
		/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
		/// @param key Field key written by the matching Save call.
		/// @param vec3 Receives the parsed value when the key and [Vector3] type match. Unchanged when they do not.
		FT_CORE_API static void LoadVector3(std::ifstream& ifs, const Common::FTDS::String& key, Math::FTVector3& vec3);
		/// @brief Reads the first unconsumed direct vector4 field with this key.
		/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
		/// @param key Field key written by the matching Save call.
		/// @param vec4 Receives the parsed value when the key and [Vector4] type match. Unchanged when they do not.
		FT_CORE_API static void LoadVector4(std::ifstream& ifs, const Common::FTDS::String& key, Math::FTVector4& vec4);
		/// @brief Copies the current pack's direct child pack names in file order.
		/// @param ifs Stream with an open buffered pack.
		/// @param names Cleared, then filled with those names. Duplicates are kept. The packs are not consumed.
		/// @note Asserts when that stream has no open pack.
		FT_CORE_API static void CopyChildDataPackNames(std::ifstream& ifs, Common::FTDS::DynamicArray<Common::FTDS::String>& names);
		/// @brief Copies the [type] of the first unconsumed direct field with this key.
		/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
		/// @param key Field key written by the matching Save call.
		/// @param typeName Receives the type text, such as int or string. The field stays unconsumed.
		/// @note Parent is saved as int when an actor has a parent and as string NULL OBJECT otherwise.
		FT_CORE_API static void CopyUnconsumedFieldType(std::ifstream& ifs, const Common::FTDS::String& key, Common::FTDS::String& typeName);
		/// @brief Copies one unconsumed direct entry without consuming it.
		/// @param ifs Stream with an open buffered pack.
		/// @param unconsumedIndex Zero is the first unconsumed direct entry. Later indexes skip consumed entries.
		/// @param isPack Receives true when that entry is a child pack.
		/// @param key Receives the pack name or field key.
		/// @param typeName Receives the field [type]. Empty for a child pack.
		/// @return False when no pack is open or the index is past the unconsumed entries.
		FT_CORE_API static bool CopyUnconsumedEntry(
			std::ifstream& ifs,
			size_t unconsumedIndex,
			bool& isPack,
			Common::FTDS::String& key,
			Common::FTDS::String& typeName);

		// template <typename RESOURCE>
		// static  void LoadResource(std::ifstream& ifs, RESOURCE*& res, Common::FTDS::HashMap<RESOURCE*>* map)
		//{
		//	Common::FTDS::String key;
		//	LoadBasicString(ifs, key);
		//	if (key.NotEqual(Common::ChunkKey::NullVal::NULL_OBJECT))
		//	{
		//		::FTDS::Record<RESOURCE*>* node = map->At(key);
		//		if (node)
		//			res = node->Value();
		//		else
		//			res = nullptr;
		//	}
		// }

		/// @brief Extracts a vector3 value from a serialized text line.
		/// @param line Text line to parse or modify.
		/// @param arg Receives the parsed value.
		FT_CORE_API static void ParseVector3(Common::FTDS::String& line, Math::FTVector3& arg);
		/// @brief Extracts a vector2 value from a serialized text line.
		/// @param line Text line to parse or modify.
		/// @param arg Receives the parsed value.
		FT_CORE_API static void ParseVector2(Common::FTDS::String& line, Math::FTVector2& arg);
		/// @brief Extracts a vector4 value from a serialized text line.
		/// @param line Text line to parse or modify.
		/// @param arg Receives the parsed value.
		FT_CORE_API static void ParseVector4(Common::FTDS::String& line, Math::FTVector4& arg);

		/// @brief Extracts a int value from a serialized text line.
		/// @param line Text line to parse or modify.
		/// @param arg Receives the parsed value.
		FT_CORE_API static void ParseInt(Common::FTDS::String& line, int& arg);
		/// @brief Extracts a unsigned int value from a serialized text line.
		/// @param line Text line to parse or modify.
		/// @param arg Receives the parsed value.
		FT_CORE_API static void ParseUnsignedInt(Common::FTDS::String& line, unsigned int& arg);
		/// @brief Extracts a size value from a serialized text line.
		/// @param line Text line to parse or modify.
		/// @param arg Receives the parsed value.
		FT_CORE_API static void ParseSize(Common::FTDS::String& line, size_t& arg);
		/// @brief Extracts a float value from a serialized text line.
		/// @param line Text line to parse or modify.
		/// @param arg Receives the parsed value.
		FT_CORE_API static void ParseFloat(Common::FTDS::String& line, float& arg);
		/// @brief Extracts a bool value from a serialized text line.
		/// @param line Text line to parse or modify.
		/// @param arg Receives the parsed value.
		FT_CORE_API static void ParseBool(Common::FTDS::String& line, bool& arg);
		/// @brief Extracts a string value from a serialized text line.
		/// @param line Text line to parse or modify.
		/// @param arg Receives the parsed value.
		FT_CORE_API static void ParseString(Common::FTDS::String& line, Common::FTDS::String& arg);

	public:
		// Initialize identation, start a new list of item
		/// @brief Writes an opening .chunk data-pack marker for the supplied key.
		/// @param ofs Output stream receiving the serialized data.
		/// @param dataPackKey Key identifying the serialized data-pack section.
		FT_CORE_API static void BeginDataPackSave(std::ofstream& ofs, Common::FTDS::String dataPackKey);
		/// @brief Writes the closing marker for the current .chunk data pack.
		/// @param ofs Output stream receiving the serialized data.
		/// @param dataPackKey Key identifying the serialized data-pack section.
		FT_CORE_API static void EndDataPackSave(std::ofstream& ofs, Common::FTDS::String dataPackKey);
		/// @brief Flushes the accumulated serialization buffer to the output stream.
		/// @param ofs Output stream receiving the serialized data.
		FT_CORE_API static void SaveBufferToFile(std::ofstream& ofs);
		/// @brief Reports whether a data-pack save is not already open.
		/// @return True when no save pack is on the stack.
		FT_CORE_API static bool IsSaveStackClear();
		/// @brief Moves the accumulated save lines into the destination and clears the buffer.
		/// @param lines Receives the buffered lines.
		FT_CORE_API static void TakeSaveBuffer(std::list<Common::FTDS::String>& lines);
		/// @brief Puts lines back into the save buffer without counting them as a new pack.
		/// @param lines Lines to restore. The list is emptied.
		FT_CORE_API static void RestoreSaveBuffer(std::list<Common::FTDS::String>& lines);
		/// @brief Appends one previously captured pack to the open save and counts it as one item.
		/// @param lines Lines produced by a completed Begin/End pair.
		FT_CORE_API static void AppendSavedPack(const std::list<Common::FTDS::String>& lines);

		/// @brief Writes a named vector2 value in the engine's .chunk text format.
		/// @param ofs Output stream receiving the serialized data.
		/// @param valName Key written before the serialized value.
		/// @param vec2 Two-dimensional vector read or written.
		/// @note Writes to the supplied stream at its current position.
		FT_CORE_API static void SaveVector2(std::ofstream& ofs, const Common::FTDS::String& valName, const Math::FTVector2& vec2);
		/// @brief Writes a named vector3 value in the engine's .chunk text format.
		/// @param ofs Output stream receiving the serialized data.
		/// @param valName Key written before the serialized value.
		/// @param vec3 Three-dimensional vector read or written.
		/// @note Writes to the supplied stream at its current position.
		FT_CORE_API static void SaveVector3(std::ofstream& ofs, const Common::FTDS::String& valName, const Math::FTVector3& vec3);
		/// @brief Writes a named vector4 value in the engine's .chunk text format.
		/// @param ofs Output stream receiving the serialized data.
		/// @param valName Key written before the serialized value.
		/// @param vec4 Four-dimensional vector read or written.
		/// @note Writes to the supplied stream at its current position.
		FT_CORE_API static void SaveVector4(std::ofstream& ofs, const Common::FTDS::String& valName, const Math::FTVector4& vec4);

		/// @brief Writes a named int value in the engine's .chunk text format.
		/// @param ofs Output stream receiving the serialized data.
		/// @param valName Key written before the serialized value.
		/// @param intVal Integer value read, written, or edited.
		/// @note Writes to the supplied stream at its current position.
		FT_CORE_API static void SaveInt(std::ofstream& ofs, const Common::FTDS::String& valName, const int& intVal);
		/// @brief Writes a named unsigned int value in the engine's .chunk text format.
		/// @param ofs Output stream receiving the serialized data.
		/// @param valName Key written before the serialized value.
		/// @param intVal Integer value read, written, or edited.
		/// @note Writes to the supplied stream at its current position.
		FT_CORE_API static void SaveUnsignedInt(std::ofstream& ofs, const Common::FTDS::String& valName, const unsigned int& intVal);
		/// @brief Writes a named size value in the engine's .chunk text format.
		/// @param ofs Output stream receiving the serialized data.
		/// @param valName Key written before the serialized value.
		/// @param sizeVal Size value read or written.
		/// @note Writes to the supplied stream at its current position.
		FT_CORE_API static void SaveSize(std::ofstream& ofs, const Common::FTDS::String& valName, const size_t& sizeVal);
		/// @brief Writes a named float value in the engine's .chunk text format.
		/// @param ofs Output stream receiving the serialized data.
		/// @param valName Key written before the serialized value.
		/// @param floatVal Floating-point value read, written, or edited.
		/// @note Writes to the supplied stream at its current position.
		FT_CORE_API static void SaveFloat(std::ofstream& ofs, const Common::FTDS::String& valName, const float& floatVal);
		/// @brief Writes a named string value in the engine's .chunk text format.
		/// @param ofs Output stream receiving the serialized data.
		/// @param valName Key written before the serialized value.
		/// @param strVal String value read or written.
		/// @note Writes to the supplied stream at its current position.
		FT_CORE_API static void SaveString(std::ofstream& ofs, Common::FTDS::String& valName, const Common::FTDS::String& strVal);
		/// @brief Writes a named string value in the engine's .chunk text format.
		/// @param ofs Output stream receiving the serialized data.
		/// @param valName Key written before the serialized value.
		/// @param strVal String value read or written.
		/// @note Writes to the supplied stream at its current position.
		FT_CORE_API static void SaveString(std::ofstream& ofs, const char* valName, const Common::FTDS::String& strVal);
		/// @brief Writes a named string value in the engine's .chunk text format.
		/// @param ofs Output stream receiving the serialized data.
		/// @param valName Key written before the serialized value.
		/// @param strVal String value read or written.
		/// @note Writes to the supplied stream at its current position.
		FT_CORE_API static void SaveString(std::ofstream& ofs, const char* valName, const Common::FTDS::String* strVal);
		/// @brief Writes a named string value in the engine's .chunk text format.
		/// @param ofs Output stream receiving the serialized data.
		/// @param valName Key written before the serialized value.
		/// @param strVal String value read or written.
		/// @note Writes to the supplied stream at its current position.
		FT_CORE_API static void SaveString(std::ofstream& ofs, const char* valName, const char* strVal);
		/// @brief Writes a named bool value in the engine's .chunk text format.
		/// @param ofs Output stream receiving the serialized data.
		/// @param valName Key written before the serialized value.
		/// @param boolVal Boolean value to serialize or convert.
		/// @note Writes to the supplied stream at its current position.
		FT_CORE_API static void SaveBool(std::ofstream& ofs, const Common::FTDS::String& valName, const bool& boolVal);

	public:
		/// @brief Returns the line used by this file iohelper.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @param str Text used by the operation.
		/// @param delimiter Character that terminates the input line.
		/// @return Current value of the line flag.
		FT_CORE_API static bool GetLine(std::ifstream& ifs, Common::FTDS::String& str, char delimiter = '\n');

		/// @brief Drops buffered pack state for one load stream before the ifstream is destroyed.
		/// @param ifs Stream that may still be registered in the internal load map.
		FT_CORE_API static void EndBufferedLoad(std::ifstream& ifs);

		/// @brief RAII wrapper that calls EndBufferedLoad on destruction (safe if no pack was opened).
		class BufferedLoadScope
		{
		public:
			explicit BufferedLoadScope(std::ifstream& stream) noexcept
				: mStream(stream)
			{
			}

			BufferedLoadScope(const BufferedLoadScope&) = delete;
			BufferedLoadScope& operator=(const BufferedLoadScope&) = delete;

			~BufferedLoadScope() { EndBufferedLoad(mStream); }

		private:
			std::ifstream& mStream;
		};
		/// @brief Marks the current open buffered pack consumed without loading.
		/// @param ifs Stream with an open buffered pack on the stack.
		/// @param collapseFinishedParents When true, pops finished parent packs after the current one.
		FT_CORE_API static void DiscardOpenBufferedPack(std::ifstream& ifs, bool collapseFinishedParents = true);
		/// @brief Closes the current pack when its name matches. No-op when that pack was already popped.
		/// @param ifs Stream with buffered pack state.
		/// @param name Pack name that must be the current top of the stack.
		FT_CORE_API static void DiscardOpenBufferedPackNamed(std::ifstream& ifs, const Common::FTDS::String& name);
		/// @brief Drops all buffered pack state (process or session shutdown).
		FT_CORE_API static void ReleaseAllBufferedLoads();
		/// @brief Clears in-memory chunk save buffers without writing to disk.
		FT_CORE_API static void ReleaseSaveBuffers();

	private:
		// Save stacks live in FileIOHelper.cpp and are deleted by ReleaseSaveBuffers.
		static size_t			  mDataPackIdent;
		static Common::FTDS::String mItemIdent;

		// static inline void SaveVector2(std::ofstream& ofs, const Common::FTDS::String& valName, const b2Vec2& vec2);
	};
} // namespace Common

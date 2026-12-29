// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "FileSystem/FileIOHelper.h"

#include <chrono>
#include <fstream>
#include <string>
#include <unordered_map>
#include <vector>

namespace Common
{
	namespace
	{
		// #region agent log
		void AgentDebugLog588014(const char* hypothesisId, const char* location, const char* message, const char* dataJson)
		{
			const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::system_clock::now().time_since_epoch()).count();
			std::ofstream out(R"(F:\2026_01\FoxtrotEngine\.cursor\debug-588014.log)", std::ios::app);
			if (!out)
				return;
			out << "{\"sessionId\":\"588014\",\"hypothesisId\":\"" << hypothesisId << "\",\"location\":\"" << location
				<< "\",\"message\":\"" << message << "\",\"data\":" << dataJson << ",\"timestamp\":" << ms << "}\n";
		}

		// #region agent log
		void AgentDebugLogAcea32(const char* hypothesisId, const char* location, const char* message, const char* dataJson)
		{
			const auto ms = std::chrono::duration_cast<std::chrono::milliseconds>(
				std::chrono::system_clock::now().time_since_epoch()).count();
			std::ofstream out(R"(F:\2026_01\FoxtrotEngine\.cursor\debug-acea32.log)", std::ios::app);
			if (!out)
				return;
			out << "{\"sessionId\":\"acea32\",\"runId\":\"post-fix\",\"hypothesisId\":\"" << hypothesisId
				<< "\",\"location\":\"" << location << "\",\"message\":\"" << message << "\",\"data\":" << dataJson
				<< ",\"timestamp\":" << ms << "}\n";
		}
		// #endregion
		// #endregion

		struct Pack;

		struct PackEntry
		{
			bool				 IsPack;
			bool				 Consumed;
			Common::FTDS::String Key;
			Common::FTDS::String TypeName;
			Common::FTDS::String ValueLine;
			Pack*				 Child;

			PackEntry()
				: IsPack(false)
				, Consumed(false)
				, Child(nullptr)
			{
			}
		};

		struct Pack
		{
			Common::FTDS::String   Name;
			std::vector<PackEntry> Entries;

			~Pack()
			{
				for (PackEntry& entry : Entries)
				{
					delete entry.Child;
					entry.Child = nullptr;
				}
			}
		};

		struct StreamPacks
		{
			std::vector<Pack*> Stack;
			Pack*			   Root;

			StreamPacks()
				: Root(nullptr)
			{
			}

			~StreamPacks()
			{
				delete Root;
				Root = nullptr;
				Stack.clear();
			}
		};

		std::unordered_map<std::ifstream*, StreamPacks*>* gLoadPacks = nullptr;

		std::unordered_map<std::ifstream*, StreamPacks*>& LoadPacks()
		{
			if (!gLoadPacks)
				gLoadPacks = DBG_NEW std::unordered_map<std::ifstream*, StreamPacks*>();
			return *gLoadPacks;
		}

		void ReleaseLoadPacks()
		{
			if (!gLoadPacks)
				return;
			for (std::unordered_map<std::ifstream*, StreamPacks*>::iterator it = gLoadPacks->begin(); it != gLoadPacks->end(); ++it)
				delete it->second;
			delete gLoadPacks;
			gLoadPacks = nullptr;
		}

		struct ChunkSaveStacks
		{
			std::list<Common::FTDS::String> DataBuffer;
			std::list<int>					ItemCounts;
			std::list<Common::FTDS::String> CurrentDataPack;
		};

		ChunkSaveStacks* gChunkSaveStacks = nullptr;

		ChunkSaveStacks& Stacks()
		{
			if (!gChunkSaveStacks)
				gChunkSaveStacks = DBG_NEW ChunkSaveStacks();
			return *gChunkSaveStacks;
		}

		StreamPacks* FindPacks(std::ifstream& ifs)
		{
			if (!gLoadPacks)
				return nullptr;
			std::unordered_map<std::ifstream*, StreamPacks*>::iterator found = gLoadPacks->find(&ifs);
			if (found == gLoadPacks->end())
				return nullptr;
			return found->second;
		}

		bool AllEntriesConsumed(const Pack* pack)
		{
			// Zero-entry packs are vacuously "done" but must stay on the stack until explicitly closed.
			if (!pack || pack->Entries.empty())
				return false;
			for (const PackEntry& entry : pack->Entries)
			{
				if (!entry.Consumed)
					return false;
			}
			return true;
		}

		void DiscardPackTree(Pack* pack)
		{
			if (!pack)
				return;
			for (PackEntry& entry : pack->Entries)
			{
				entry.Consumed = true;
				if (entry.IsPack && entry.Child)
					DiscardPackTree(entry.Child);
			}
		}

		void PopFinishedPacks(std::ifstream& ifs)
		{
			if (!gLoadPacks)
				return;
			std::unordered_map<std::ifstream*, StreamPacks*>::iterator found = gLoadPacks->find(&ifs);
			if (found == gLoadPacks->end())
				return;

			StreamPacks* state = found->second;
			while (!state->Stack.empty() && AllEntriesConsumed(state->Stack.back()))
				state->Stack.pop_back();
			if (!state->Stack.empty())
				return;

			delete state;
			gLoadPacks->erase(found);
		}

		void DetachStreamPacks(std::ifstream& ifs)
		{
			if (!gLoadPacks)
				return;
			std::unordered_map<std::ifstream*, StreamPacks*>::iterator found = gLoadPacks->find(&ifs);
			if (found == gLoadPacks->end())
				return;

			delete found->second;
			gLoadPacks->erase(found);
		}

		bool IsPackHeader(const Common::FTDS::String& line)
		{
			const bool hasCount = line.RFind("<") != -1 && line.RFind(">") != -1;
			const bool hasType	= line.RFind("[") != -1;
			return hasCount && !hasType;
		}

		void StripLeadingTabs(Common::FTDS::String& text)
		{
			while (0 < text.GetLength() && text.At(0) == '\t')
				text.SubStr(1, text.GetLength() - 1);
		}

		void ParsePackHeader(Common::FTDS::String& line, Common::FTDS::String& name, size_t& count)
		{
			line.ExtractUntilFirst(name, "<");
			name.ExtractFromLast("\t");
			StripLeadingTabs(name);
			Common::FTDS::String countStr;
			line.ExtractBracketedVal(countStr, "<", ">");
			count = static_cast<size_t>(std::stoi(countStr.C_Str()));
		}

		bool FieldKeyMatches(const Common::FTDS::String& stored, const Common::FTDS::String& lookup)
		{
			if (stored == lookup)
				return true;

			Common::FTDS::String storedKey;
			Common::FTDS::String lookupKey;
			storedKey.Assign(stored);
			lookupKey.Assign(lookup);
			StripLeadingTabs(storedKey);
			StripLeadingTabs(lookupKey);
			return storedKey == lookupKey;
		}

		void ParseFieldHeader(Common::FTDS::String& line, Common::FTDS::String& key, Common::FTDS::String& typeName)
		{
			line.ExtractUntilLast(key, "[");
			key.ExtractFromLast("\t");
			StripLeadingTabs(key);
			line.ExtractBracketedVal(typeName, "[", "]");
		}

		Pack* ReadPackEntries(std::ifstream& ifs, const Common::FTDS::String& name, size_t count);

		PackEntry ReadDirectEntry(std::ifstream& ifs)
		{
			PackEntry			 entry;
			Common::FTDS::String line;
			const bool			 got = FileIOHelper::GetLine(ifs, line);
			assert(got);
			if (!got)
				return entry;

			if (IsPackHeader(line))
			{
				Common::FTDS::String childName;
				size_t				 childCount = 0;
				ParsePackHeader(line, childName, childCount);
				StripLeadingTabs(childName);
				entry.IsPack = true;
				entry.Key.Assign(childName);
				entry.Child = ReadPackEntries(ifs, childName, childCount);
				return entry;
			}

			ParseFieldHeader(line, entry.Key, entry.TypeName);
			const bool gotValue = FileIOHelper::GetLine(ifs, entry.ValueLine);
			assert(gotValue);
			return entry;
		}

		Pack* ReadPackEntries(std::ifstream& ifs, const Common::FTDS::String& name, size_t count)
		{
			Pack* pack = DBG_NEW Pack();
			pack->Name.Assign(name);
			pack->Entries.reserve(count);
			for (size_t index = 0; index < count; ++index)
				pack->Entries.push_back(ReadDirectEntry(ifs));
			return pack;
		}

		std::pair<size_t, Common::FTDS::String> OpenBufferedChild(
			std::ifstream& ifs, StreamPacks& state, const Common::FTDS::String& key)
		{
			Pack*	   current = state.Stack.back();
			PackEntry* found   = nullptr;
			for (PackEntry& entry : current->Entries)
			{
				if (entry.Consumed || !entry.IsPack)
					continue;
				if (!FieldKeyMatches(entry.Key, key))
					continue;
				found = &entry;
				break;
			}

			if (!found || !found->Child)
			{
				// #region agent log
				{
					std::string data = "{\"key\":\"";
					data += key.C_Str() ? key.C_Str() : "";
					data += "\",\"stackSize\":";
					data += std::to_string(state.Stack.size());
					data += "}";
					AgentDebugLog588014("B", "FileIOHelper.cpp:OpenBufferedChild", "child_not_found", data.c_str());
				}
				// #endregion
				return std::make_pair(static_cast<size_t>(0), Common::FTDS::String());
			}

			const size_t		 count = found->Child->Entries.size();
			Common::FTDS::String name;
			name.Assign(found->Child->Name);
			found->Consumed = true;
			state.Stack.push_back(found->Child);
			PopFinishedPacks(ifs);
			return std::make_pair(count, name);
		}

		struct FieldMatch
		{
			bool				 Found;
			bool				 TypeOk;
			Common::FTDS::String ValueLine;

			FieldMatch()
				: Found(false)
				, TypeOk(false)
			{
			}
		};

		FieldMatch TakeField(std::ifstream& ifs, const Common::FTDS::String& key, const char* typeName)
		{
			FieldMatch	 match;
			StreamPacks* state = FindPacks(ifs);
			if (!state || state->Stack.empty())
				return match;

			Pack* current = state->Stack.back();
			for (PackEntry& entry : current->Entries)
			{
				if (entry.Consumed || entry.IsPack)
					continue;
				if (!FieldKeyMatches(entry.Key, key))
					continue;

				match.Found = true;
				Common::FTDS::String storedType;
				storedType.Assign(entry.TypeName);
				StripLeadingTabs(storedType);
				match.TypeOk = storedType.Equal(typeName);
				if (!match.TypeOk)
					return match;

				match.ValueLine.Assign(entry.ValueLine);
				entry.Consumed = true;
				PopFinishedPacks(ifs);
				return match;
			}

			// assert(match.Found);
			return match;
		}

		// A buffered pack has already moved the stream past its entries. No-key reads
		// inside that pack take the next unconsumed entry so existing LoadProperties
		// still receive the saved value.
		bool TakeNextBufferedValue(std::ifstream& ifs, Common::FTDS::String& valueLine, bool& found)
		{
			found			   = false;
			StreamPacks* state = FindPacks(ifs);
			if (!state || state->Stack.empty())
				return false;

			Pack* current = state->Stack.back();
			for (PackEntry& entry : current->Entries)
			{
				if (entry.Consumed)
					continue;

				assert(!entry.IsPack);
				if (entry.IsPack)
					return true;

				found = true;
				valueLine.Assign(entry.ValueLine);
				entry.Consumed = true;
				PopFinishedPacks(ifs);
				return true;
			}

			return true;
		}

		std::pair<size_t, Common::FTDS::String> OpenNextBufferedChild(std::ifstream& ifs, StreamPacks& state)
		{
			Pack*	   current = state.Stack.back();
			PackEntry* found   = nullptr;
			for (PackEntry& entry : current->Entries)
			{
				if (entry.Consumed || !entry.IsPack)
					continue;
				found = &entry;
				break;
			}

			if (!found || !found->Child)
				return std::make_pair(static_cast<size_t>(0), Common::FTDS::String());

			const size_t		 count = found->Child->Entries.size();
			Common::FTDS::String name;
			name.Assign(found->Child->Name);
			found->Consumed = true;
			state.Stack.push_back(found->Child);
			PopFinishedPacks(ifs);
			return std::make_pair(count, name);
		}
	} // namespace

	size_t							Common::FileIOHelper::mDataPackIdent   = 0;
	Common::FTDS::String			Common::FileIOHelper::mItemIdent	   = Common::FTDS::String(mDataPackIdent, '\t');

	// This function is less safe since there is no assert to check data pack name
	/// @brief Reads the opening .chunk data-pack marker and determines its key and entry count.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @return Pair containing the entry count and parsed data-pack key.
	std::pair<size_t, Common::FTDS::String> Common::FileIOHelper::BeginDataPackLoad(std::ifstream& ifs)
	{
		if (StreamPacks* state = FindPacks(ifs))
		{
			if (!state->Stack.empty())
				return OpenNextBufferedChild(ifs, *state);
		}

		Common::FTDS::String loadedDataPackKey;
		GetLine(ifs, loadedDataPackKey, '\n');

		// Parse data pack key
		Common::FTDS::String name;
		loadedDataPackKey.ExtractUntilLast(name, "<");
		if (name.IsEmpty())
			return std::make_pair(0, Common::ChunkKey::NullVal::NULL_OBJECT);
		name.ExtractFromLast("\t");

		// Parse data pack name
		Common::FTDS::String countStr;
		loadedDataPackKey.ExtractBracketedVal(countStr, "<", ">");
		size_t count = std::stoi(countStr.C_Str());

		// std::cout << "Parsing data pack : " << name << '\n';
		// std::cout << name << '\n';

		return std::make_pair(count, name);
	}

	/// @brief Reads the next pack header from the stream and checks its name.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @param dataPackKey Pack name expected on the next header.
	/// @return Pair containing the entry count and parsed data-pack key.
	std::pair<size_t, Common::FTDS::String> Common::FileIOHelper::BeginDataPackLoad(std::ifstream& ifs, const char* dataPackKey)
	{
		Common::FTDS::String key(dataPackKey);
		return BeginDataPackLoad(ifs, key);
	}

	/// @brief Reads the next pack header from the stream and checks its name.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @param dataPackKey Temporary pack name.
	/// @return Pair containing the entry count and parsed data-pack key.
	std::pair<size_t, Common::FTDS::String> Common::FileIOHelper::BeginDataPackLoad(std::ifstream& ifs, Common::FTDS::String&& dataPackKey)
	{
		return BeginDataPackLoad(ifs, static_cast<const Common::FTDS::String&>(dataPackKey));
	}

	/// @brief Opens the named pack and buffers its direct entries for keyed reads.
	/// @param ifs Input stream that owns the pack. Pack state is stored under this stream's address.
	/// @param dataPackKey Pack name. Pass a String lvalue. A root call reads the next header and checks this name.
	/// @return Pair containing the direct entry count and parsed pack name.
	std::pair<size_t, Common::FTDS::String> Common::FileIOHelper::BeginDataPackLoad(std::ifstream& ifs, const Common::FTDS::String& dataPackKey)
	{
		// #region agent log
		{
			StreamPacks* stateBefore = FindPacks(ifs);
			const size_t stackBefore = stateBefore ? stateBefore->Stack.size() : 0;
			const bool	 hasState	 = stateBefore != nullptr;
			std::string	 data		 = "{\"packKey\":\"";
			data += dataPackKey.C_Str() ? dataPackKey.C_Str() : "";
			data += "\",\"hasState\":";
			data += hasState ? "true" : "false";
			data += ",\"stackBefore\":";
			data += std::to_string(stackBefore);
			data += "}";
			AgentDebugLog588014("B", "FileIOHelper.cpp:BeginDataPackLoad(key)", "enter", data.c_str());
		}
		// #endregion
		if (StreamPacks* state = FindPacks(ifs))
		{
			if (!state->Stack.empty())
				return OpenBufferedChild(ifs, *state, dataPackKey);
		}

		Common::FTDS::String line;
		const bool			 got = GetLine(ifs, line);
		assert(got);
		Common::FTDS::String name;
		size_t				 count = 0;
		if (got)
			ParsePackHeader(line, name, count);

		if (!(name == dataPackKey))
		{
			printf("name mismatch!\n");
			// #region agent log
			{
				std::string data = "{\"expected\":\"";
				data += dataPackKey.C_Str() ? dataPackKey.C_Str() : "";
				data += "\",\"got\":\"";
				data += name.C_Str() ? name.C_Str() : "";
				data += "\"}";
				AgentDebugLog588014("B", "FileIOHelper.cpp:BeginDataPackLoad(key)", "name_mismatch", data.c_str());
				AgentDebugLogAcea32("C", "FileIOHelper.cpp:BeginDataPackLoad(key)", "name_mismatch", data.c_str());
			}
			// #endregion
		}
		assert(name == dataPackKey);

		Pack*		 pack	 = ReadPackEntries(ifs, name, count);
		StreamPacks* created = DBG_NEW StreamPacks();
		created->Root		 = pack;
		created->Stack.push_back(pack);
		LoadPacks()[&ifs] = created;
		PopFinishedPacks(ifs);
		return std::make_pair(count, name);
	}

	/// @brief Reads the next serialized int value and stores it in the output argument.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @param intVal Integer value read, written, or edited.
	/// @note Advances the stream position and updates the destination state.
	void FileIOHelper::LoadInt(std::ifstream& ifs, int& intVal)
	{
		Common::FTDS::String buffered;
		bool				 found = false;
		if (TakeNextBufferedValue(ifs, buffered, found))
		{
			if (found)
				ParseInt(buffered, intVal);
			return;
		}

		// Parse data information.
		Common::FTDS::String line;
		GetLine(ifs, line, '\n');

		Common::FTDS::String name;
		line.ExtractUntilLast(name, "[");

		Common::FTDS::String typeNameStr;
		line.ExtractBracketedVal(typeNameStr, "[", "]");
		line.Clear();

		// Parse the actual data.
		GetLine(ifs, line, '\n');
		ParseInt(line, intVal);
	}

	/// @brief Reads the next serialized unsigned int value and stores it in the output argument.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @param intVal Integer value read, written, or edited.
	/// @note Advances the stream position and updates the destination state.
	void FileIOHelper::LoadUnsignedInt(std::ifstream& ifs, unsigned int& intVal)
	{
		Common::FTDS::String buffered;
		bool				 found = false;
		if (TakeNextBufferedValue(ifs, buffered, found))
		{
			if (found)
				ParseUnsignedInt(buffered, intVal);
			return;
		}

		// Parse data information.
		Common::FTDS::String line;
		GetLine(ifs, line, '\n');

		Common::FTDS::String name;
		line.ExtractUntilLast(name, "[");

		Common::FTDS::String typeNameStr;
		line.ExtractBracketedVal(typeNameStr, "[", "]");
		line.Clear();

		// Parse the actual data.
		GetLine(ifs, line, '\n');
		ParseUnsignedInt(line, intVal);
	}

	/// @brief Reads the next serialized size value and stores it in the output argument.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @param sizeVal Size value read or written.
	/// @note Advances the stream position and updates the destination state.
	void FileIOHelper::LoadSize(std::ifstream& ifs, size_t& sizeVal)
	{
		Common::FTDS::String buffered;
		bool				 found = false;
		if (TakeNextBufferedValue(ifs, buffered, found))
		{
			if (found)
				ParseSize(buffered, sizeVal);
			return;
		}

		// Parse data information.
		Common::FTDS::String line;
		GetLine(ifs, line, '\n');

		Common::FTDS::String name;
		line.ExtractUntilLast(name, "[");

		Common::FTDS::String typeNameStr;
		line.ExtractBracketedVal(typeNameStr, "[", "]");
		line.Clear();

		// Parse the actual data.
		GetLine(ifs, line, '\n');
		ParseSize(line, sizeVal);
	}

	/// @brief Reads the next serialized float value and stores it in the output argument.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @param floatVal Floating-point value read, written, or edited.
	/// @note Advances the stream position and updates the destination state.
	void FileIOHelper::LoadFloat(std::ifstream& ifs, float& floatVal)
	{
		Common::FTDS::String buffered;
		bool				 found = false;
		if (TakeNextBufferedValue(ifs, buffered, found))
		{
			if (found)
				ParseFloat(buffered, floatVal);
			return;
		}

		// Parse data information.
		Common::FTDS::String line;
		GetLine(ifs, line, '\n');

		Common::FTDS::String name;
		line.ExtractUntilLast(name, "[");

		Common::FTDS::String typeNameStr;
		line.ExtractBracketedVal(typeNameStr, "[", "]");
		line.Clear();

		// Parse the actual data.
		GetLine(ifs, line, '\n');
		ParseFloat(line, floatVal);
	}

	/// @brief Reads the next serialized bool value and stores it in the output argument.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @param boolVal Boolean value to serialize or convert.
	/// @note Advances the stream position and updates the destination state.
	void FileIOHelper::LoadBool(std::ifstream& ifs, bool& boolVal)
	{
		Common::FTDS::String buffered;
		bool				 found = false;
		if (TakeNextBufferedValue(ifs, buffered, found))
		{
			if (found)
				ParseBool(buffered, boolVal);
			return;
		}

		// Parse data information.
		Common::FTDS::String line;
		GetLine(ifs, line, '\n');

		Common::FTDS::String name;
		line.ExtractUntilLast(name, "[");

		Common::FTDS::String typeNameStr;
		line.ExtractBracketedVal(typeNameStr, "[", "]");
		line.Clear();

		// Parse the actual data.
		GetLine(ifs, line, '\n');
		ParseBool(line, boolVal);
	}

	/// @brief Reads the next serialized basic string value and stores it in the output argument.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @param strVal String value read or written.
	/// @note Advances the stream position and updates the destination state.
	void FileIOHelper::LoadBasicString(std::ifstream& ifs, Common::FTDS::String& strVal)
	{
		Common::FTDS::String buffered;
		bool				 found = false;
		if (TakeNextBufferedValue(ifs, buffered, found))
		{
			if (found)
			{
				ParseString(buffered, strVal);
				strVal.ExtractFromLast("\t");
			}
			return;
		}

		// Parse data information.
		Common::FTDS::String line;
		GetLine(ifs, line, '\n');

		Common::FTDS::String name;
		line.ExtractUntilLast(name, "[");

		Common::FTDS::String typeNameStr;
		line.ExtractBracketedVal(typeNameStr, "[", "]");
		line.Clear();

		// Parse the actual data.
		GetLine(ifs, line, '\n');
		ParseString(line, strVal);

		strVal.ExtractFromLast("\t");
	}

	/// @brief Reads the next serialized vector2 value and stores it in the output argument.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @param vec2 Two-dimensional vector read or written.
	/// @note Advances the stream position and updates the destination state.
	void FileIOHelper::LoadVector2(std::ifstream& ifs, Math::FTVector2& vec2)
	{
		Common::FTDS::String buffered;
		bool				 found = false;
		if (TakeNextBufferedValue(ifs, buffered, found))
		{
			if (found)
				ParseVector2(buffered, vec2);
			return;
		}

		// Parse data information.
		Common::FTDS::String line;
		GetLine(ifs, line, '\n');

		Common::FTDS::String name;
		line.ExtractUntilLast(name, "[");

		Common::FTDS::String typeNameStr;
		line.ExtractBracketedVal(typeNameStr, "[", "]");
		line.Clear();

		// Parse the actual data.
		GetLine(ifs, line, '\n');
		ParseVector2(line, vec2);
	}

	/// @brief Reads the next serialized vector3 value and stores it in the output argument.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @param vec3 Three-dimensional vector read or written.
	/// @note Advances the stream position and updates the destination state.
	void FileIOHelper::LoadVector3(std::ifstream& ifs, Math::FTVector3& vec3)
	{
		Common::FTDS::String buffered;
		bool				 found = false;
		if (TakeNextBufferedValue(ifs, buffered, found))
		{
			if (found)
				ParseVector3(buffered, vec3);
			return;
		}

		// Parse data information.
		Common::FTDS::String line;
		GetLine(ifs, line, '\n');

		Common::FTDS::String name;
		line.ExtractUntilLast(name, "[");

		Common::FTDS::String typeNameStr;
		line.ExtractBracketedVal(typeNameStr, "[", "]");
		line.Clear();

		// Parse the actual data.
		GetLine(ifs, line, '\n');
		ParseVector3(line, vec3);
	}

	/// @brief Reads the next serialized vector4 value and stores it in the output argument.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @param vec4 Four-dimensional vector read or written.
	/// @note Advances the stream position and updates the destination state.
	void FileIOHelper::LoadVector4(std::ifstream& ifs, Math::FTVector4& vec4)
	{
		Common::FTDS::String buffered;
		bool				 found = false;
		if (TakeNextBufferedValue(ifs, buffered, found))
		{
			if (found)
				ParseVector4(buffered, vec4);
			return;
		}

		// Parse data information.
		Common::FTDS::String line;
		GetLine(ifs, line, '\n');

		Common::FTDS::String name;
		line.ExtractUntilLast(name, "[");

		Common::FTDS::String typeNameStr;
		line.ExtractBracketedVal(typeNameStr, "[", "]");
		line.Clear();

		// Parse the actual data.
		GetLine(ifs, line, '\n');
		ParseVector4(line, vec4);
	}

	/// @brief Reads the first unconsumed direct int field with this key.
	/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
	/// @param key Field key written by the matching Save call.
	/// @param intVal Receives the parsed value when the key and [int] type match. Unchanged when they do not.
	void FileIOHelper::LoadInt(std::ifstream& ifs, const Common::FTDS::String& key, int& intVal)
	{
		FieldMatch match = TakeField(ifs, key, "int");
		if (!match.Found || !match.TypeOk)
			return;
		ParseInt(match.ValueLine, intVal);
	}

	/// @brief Reads the first unconsumed direct unsigned int field with this key.
	/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
	/// @param key Field key written by the matching Save call.
	/// @param intVal Receives the parsed value when the key and [unsigned int] type match. Unchanged when they do not.
	void FileIOHelper::LoadUnsignedInt(std::ifstream& ifs, const Common::FTDS::String& key, unsigned int& intVal)
	{
		FieldMatch match = TakeField(ifs, key, "unsigned int");
		if (!match.Found || !match.TypeOk)
			return;
		ParseUnsignedInt(match.ValueLine, intVal);
	}

	/// @brief Reads the first unconsumed direct size field with this key.
	/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
	/// @param key Field key written by the matching Save call.
	/// @param sizeVal Receives the parsed value when the key and [size] type match. Unchanged when they do not.
	void FileIOHelper::LoadSize(std::ifstream& ifs, const Common::FTDS::String& key, size_t& sizeVal)
	{
		FieldMatch match = TakeField(ifs, key, "size");
		if (!match.Found || !match.TypeOk)
			return;
		ParseSize(match.ValueLine, sizeVal);
	}

	/// @brief Reads the first unconsumed direct float field with this key.
	/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
	/// @param key Field key written by the matching Save call.
	/// @param floatVal Receives the parsed value when the key and [float] type match. Unchanged when they do not.
	void FileIOHelper::LoadFloat(std::ifstream& ifs, const Common::FTDS::String& key, float& floatVal)
	{
		FieldMatch match = TakeField(ifs, key, "float");
		if (match.Found && match.TypeOk)
		{
			ParseFloat(match.ValueLine, floatVal);
			return;
		}
		if (match.Found && !match.TypeOk)
			return;

		Common::FTDS::String buffered;
		bool				 found = false;
		if (TakeNextBufferedValue(ifs, buffered, found) && found)
			ParseFloat(buffered, floatVal);
	}

	/// @brief Reads the first unconsumed direct bool field with this key.
	/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
	/// @param key Field key written by the matching Save call.
	/// @param boolVal Receives the parsed value when the key and [bool] type match. Unchanged when they do not.
	void FileIOHelper::LoadBool(std::ifstream& ifs, const Common::FTDS::String& key, bool& boolVal)
	{
		FieldMatch match = TakeField(ifs, key, "bool");
		if (!match.Found || !match.TypeOk)
			return;
		ParseBool(match.ValueLine, boolVal);
	}

	/// @brief Reads the first unconsumed direct string field with this key.
	/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
	/// @param key Field key written by the matching Save call.
	/// @param strVal Receives the parsed value when the key and [string] type match. Unchanged when they do not.
	void FileIOHelper::LoadBasicString(std::ifstream& ifs, const Common::FTDS::String& key, Common::FTDS::String& strVal)
	{
		FieldMatch match = TakeField(ifs, key, "string");
		if (!match.Found || !match.TypeOk)
			return;
		ParseString(match.ValueLine, strVal);
		strVal.ExtractFromLast("\t");
	}

	/// @brief Reads the first unconsumed direct vector2 field with this key.
	/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
	/// @param key Field key written by the matching Save call.
	/// @param vec2 Receives the parsed value when the key and [Vector2] type match. Unchanged when they do not.
	void FileIOHelper::LoadVector2(std::ifstream& ifs, const Common::FTDS::String& key, Math::FTVector2& vec2)
	{
		FieldMatch match = TakeField(ifs, key, "Vector2");
		if (!match.Found || !match.TypeOk)
			return;
		ParseVector2(match.ValueLine, vec2);
	}

	/// @brief Reads the first unconsumed direct vector3 field with this key.
	/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
	/// @param key Field key written by the matching Save call.
	/// @param vec3 Receives the parsed value when the key and [Vector3] type match. Unchanged when they do not.
	void FileIOHelper::LoadVector3(std::ifstream& ifs, const Common::FTDS::String& key, Math::FTVector3& vec3)
	{
		FieldMatch match = TakeField(ifs, key, "Vector3");
		if (!match.Found || !match.TypeOk)
			return;
		ParseVector3(match.ValueLine, vec3);
	}

	/// @brief Reads the first unconsumed direct vector4 field with this key.
	/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
	/// @param key Field key written by the matching Save call.
	/// @param vec4 Receives the parsed value when the key and [Vector4] type match. Unchanged when they do not.
	void FileIOHelper::LoadVector4(std::ifstream& ifs, const Common::FTDS::String& key, Math::FTVector4& vec4)
	{
		FieldMatch match = TakeField(ifs, key, "Vector4");
		if (!match.Found || !match.TypeOk)
			return;
		ParseVector4(match.ValueLine, vec4);
	}

	/// @brief Copies the current pack's direct child pack names in file order.
	/// @param ifs Stream with an open buffered pack.
	/// @param names Cleared, then filled with those names. Duplicates are kept. The packs are not consumed.
	void FileIOHelper::CopyChildDataPackNames(std::ifstream& ifs, Common::FTDS::DynamicArray<Common::FTDS::String>& names)
	{
		names.Clear();
		StreamPacks* state = FindPacks(ifs);
		const bool	 open  = state && !state->Stack.empty();
		// #region agent log
		{
			std::string topPack = "null";
			if (open && state->Stack.back()->Name.C_Str() && state->Stack.back()->Name.C_Str()[0])
				topPack = state->Stack.back()->Name.C_Str();
			std::string data = "{\"hasState\":";
			data += state ? "true" : "false";
			data += ",\"stackSize\":";
			data += state ? std::to_string(state->Stack.size()) : "0";
			data += ",\"topPack\":\"";
			data += topPack;
			data += "\",\"open\":";
			data += open ? "true" : "false";
			data += "}";
			AgentDebugLog588014("A", "FileIOHelper.cpp:CopyChildDataPackNames", "pre_assert", data.c_str());
		}
		// #endregion
		assert(open);
		if (!open)
			return;

		Pack* current = state->Stack.back();
		for (const PackEntry& entry : current->Entries)
		{
			if (!entry.IsPack)
				continue;
			names.PushBack(entry.Key);
		}
	}

	/// @brief Copies the [type] of the first unconsumed direct field with this key.
	/// @param ifs Stream whose current pack is searched. A missing key leaves the output unchanged.
	/// @param key Field key written by the matching Save call.
	/// @param typeName Receives the type text, such as int or string. The field stays unconsumed.
	void FileIOHelper::CopyUnconsumedFieldType(std::ifstream& ifs, const Common::FTDS::String& key, Common::FTDS::String& typeName)
	{
		StreamPacks* state = FindPacks(ifs);
		const bool	 open  = state && !state->Stack.empty();
		assert(open);
		if (!open)
			return;

		Pack* current = state->Stack.back();
		for (const PackEntry& entry : current->Entries)
		{
			if (entry.Consumed || entry.IsPack)
				continue;
			if (!FieldKeyMatches(entry.Key, key))
				continue;

			typeName.Assign(entry.TypeName);
			return;
		}
	}

	/// @brief Copies one unconsumed direct entry without consuming it.
	/// @param ifs Stream with an open buffered pack.
	/// @param unconsumedIndex Zero is the first unconsumed direct entry.
	/// @param isPack Receives true when that entry is a child pack.
	/// @param key Receives the pack name or field key.
	/// @param typeName Receives the field [type]. Empty for a child pack.
	/// @return False when no pack is open or the index is past the unconsumed entries.
	bool FileIOHelper::CopyUnconsumedEntry(
		std::ifstream&		  ifs,
		size_t				  unconsumedIndex,
		bool&				  isPack,
		Common::FTDS::String& key,
		Common::FTDS::String& typeName)
	{
		StreamPacks* state = FindPacks(ifs);
		if (!state || state->Stack.empty())
			return false;

		size_t seen	   = 0;
		Pack*  current = state->Stack.back();
		for (const PackEntry& entry : current->Entries)
		{
			if (entry.Consumed)
				continue;
			if (seen != unconsumedIndex)
			{
				++seen;
				continue;
			}

			isPack = entry.IsPack;
			key.Assign(entry.Key);
			if (entry.IsPack)
				typeName.Clear();
			else
				typeName.Assign(entry.TypeName);
			return true;
		}
		return false;
	}

	/// @brief Extracts a vector3 value from a serialized text line.
	/// @param line Text line to parse or modify.
	/// @param arg Receives the parsed value.
	void FileIOHelper::ParseVector3(Common::FTDS::String& line, Math::FTVector3& arg)
	{
		line.ExtractBracketedVal(line, "(", ")");

		Common::FTDS::String xStr;
		Common::FTDS::String yStr;
		Common::FTDS::String zStr;

		line.ExtractUntilFirst(xStr, ",");
		line.ExtractBracketedVal(yStr, ",", ",");
		line.ExtractFromLast(zStr, ",");

		float x = std::stof(xStr.C_Str());
		float y = std::stof(yStr.C_Str());
		float z = std::stof(zStr.C_Str());

		arg = Math::FTVector3(x, y, z);
	}

	/// @brief Extracts a vector2 value from a serialized text line.
	/// @param line Text line to parse or modify.
	/// @param arg Receives the parsed value.
	void FileIOHelper::ParseVector2(Common::FTDS::String& line, Math::FTVector2& arg)
	{
		line.ExtractBracketedVal(line, "(", ")");

		Common::FTDS::String xStr;
		Common::FTDS::String yStr;

		line.ExtractUntilFirst(xStr, ",");
		line.ExtractFromLast(yStr, ",");

		float x = std::stof(xStr.C_Str());
		float y = std::stof(yStr.C_Str());

		arg = Math::FTVector2(x, y);
	}

	/// @brief Extracts a vector4 value from a serialized text line.
	/// @param line Text line to parse or modify.
	/// @param arg Receives the parsed value.
	void FileIOHelper::ParseVector4(Common::FTDS::String& line, Math::FTVector4& arg)
	{
		line.ExtractBracketedVal(line, "(", ")");

		// Values at both ends.
		Common::FTDS::String xStr;
		Common::FTDS::String wStr;

		line.ExtractUntilFirst(xStr, ",");
		line.ExtractUntilLast(wStr, ",");

		// Values inbetween others.
		Common::FTDS::String inBetw;
		Common::FTDS::String yStr;
		Common::FTDS::String zStr;

		line.ExtractBracketedVal(inBetw, ",", ",");
		inBetw.ExtractUntilFirst(yStr, ",");
		inBetw.ExtractUntilLast(zStr, ",");

		float x = std::stof(xStr.C_Str());
		float y = std::stof(yStr.C_Str());
		float z = std::stof(zStr.C_Str());
		float w = std::stof(zStr.C_Str());

		arg = Math::FTVector4(x, y, z, w);
	}

	/// @brief Extracts a int value from a serialized text line.
	/// @param line Text line to parse or modify.
	/// @param arg Receives the parsed value.
	void FileIOHelper::ParseInt(Common::FTDS::String& line, int& arg)
	{
		// Remove tab identation.
		size_t tabEnd = line.RFind("\t");
		line.SubStr(tabEnd, line.GetLength());

		arg = std::stoi(line.C_Str());
	}

	/// @brief Extracts a unsigned int value from a serialized text line.
	/// @param line Text line to parse or modify.
	/// @param arg Receives the parsed value.
	void FileIOHelper::ParseUnsignedInt(Common::FTDS::String& line, unsigned int& arg)
	{
		// Remove tab identation.
		size_t tabEnd = line.RFind("\t");
		line.SubStr(tabEnd, line.GetLength());

		arg = std::stoul(line.C_Str(), nullptr, 0);
	}

	/// @brief Extracts a size value from a serialized text line.
	/// @param line Text line to parse or modify.
	/// @param arg Receives the parsed value.
	void FileIOHelper::ParseSize(Common::FTDS::String& line, size_t& arg)
	{
		// Remove tab identation.
		size_t tabEnd = line.RFind("\t");
		line.SubStr(tabEnd, line.GetLength());

		arg = static_cast<size_t>(std::stoul(line.C_Str(), nullptr, 0));
	}

	/// @brief Extracts a float value from a serialized text line.
	/// @param line Text line to parse or modify.
	/// @param arg Receives the parsed value.
	void FileIOHelper::ParseFloat(Common::FTDS::String& line, float& arg)
	{
		// Remove tab identation.
		size_t tabEnd = line.RFind("\t");
		line.SubStr(tabEnd, line.GetLength());

		arg = std::stof(line.C_Str());
	}

	/// @brief Extracts a bool value from a serialized text line.
	/// @param line Text line to parse or modify.
	/// @param arg Receives the parsed value.
	void FileIOHelper::ParseBool(Common::FTDS::String& line, bool& arg)
	{
		// Remove tab identation.
		line.ExtractFromLast("\t");
		arg = StrToBool(line);
	}

	/// @brief Extracts a string value from a serialized text line.
	/// @param line Text line to parse or modify.
	/// @param arg Receives the parsed value.
	void FileIOHelper::ParseString(Common::FTDS::String& line, Common::FTDS::String& arg)
	{
		// Remove tab identation.
		size_t tabEnd = line.RFind("\t");
		line.SubStr(tabEnd, line.GetLength());

		arg.Assign(line);
	}

	/// @brief Writes an opening .chunk data-pack marker for the supplied key.
	/// @param ofs Output stream receiving the serialized data.
	/// @param dataPackKey Key identifying the serialized data-pack section.
	void FileIOHelper::BeginDataPackSave(std::ofstream& ofs, Common::FTDS::String dataPackKey)
	{
		mDataPackIdent = Stacks().ItemCounts.size();
		mItemIdent	   = Common::FTDS::String(mDataPackIdent + 1, '\t');

		if (0 < Stacks().ItemCounts.size())
		{
			++Stacks().ItemCounts.back();
		}
		Stacks().ItemCounts.push_back(0);
		Stacks().CurrentDataPack.push_back(dataPackKey);
	}

	/// @brief Writes the closing marker for the current .chunk data pack.
	/// @param ofs Output stream receiving the serialized data.
	/// @param dataPackKey Key identifying the serialized data-pack section.
	void FileIOHelper::EndDataPackSave(std::ofstream& ofs, Common::FTDS::String dataPackKey)
	{
		assert(Stacks().CurrentDataPack.back() == dataPackKey);

		int itemCount = Stacks().ItemCounts.back();
		Stacks().ItemCounts.pop_back();
		Stacks().CurrentDataPack.pop_back();
		mDataPackIdent = Stacks().ItemCounts.size();
		mItemIdent	   = Common::FTDS::String(mDataPackIdent + 1, '\t');

		// Returning to the datapack ident level
		Common::FTDS::String title = Common::FTDS::String(mDataPackIdent, '\t') + dataPackKey.C_Str() + "<" + std::to_string(itemCount).c_str() + ">";
		Stacks().DataBuffer.push_back(title);
	}

	/// @brief Flushes the accumulated serialization buffer to the output stream.
	/// @param ofs Output stream receiving the serialized data.
	void FileIOHelper::SaveBufferToFile(std::ofstream& ofs)
	{
		// Key & Value pairs = size() * 2
		std::list<Common::FTDS::String>::reverse_iterator iter = Stacks().DataBuffer.rbegin();
		for (; iter != Stacks().DataBuffer.rend(); ++iter)
		{
			ofs << (*iter).C_Str() << '\n';
		}
		Stacks().DataBuffer.clear();
	}

	/// @brief Reports whether a data-pack save is not already open.
	/// @return True when no save pack is on the stack.
	bool FileIOHelper::IsSaveStackClear()
	{
		if (!gChunkSaveStacks)
			return true;
		return gChunkSaveStacks->ItemCounts.empty() && gChunkSaveStacks->CurrentDataPack.empty();
	}

	/// @brief Moves the accumulated save lines into the destination and clears the buffer.
	/// @param lines Receives the buffered lines.
	void FileIOHelper::TakeSaveBuffer(std::list<Common::FTDS::String>& lines)
	{
		lines.clear();
		lines.splice(lines.end(), Stacks().DataBuffer);
	}

	/// @brief Puts lines back into the save buffer without counting them as a new pack.
	/// @param lines Lines to restore. The list is emptied.
	void FileIOHelper::RestoreSaveBuffer(std::list<Common::FTDS::String>& lines)
	{
		Stacks().DataBuffer.splice(Stacks().DataBuffer.end(), lines);
	}

	/// @brief Appends one previously captured pack to the open save and counts it as one item.
	/// @param lines Lines produced by a completed Begin/End pair.
	void FileIOHelper::AppendSavedPack(const std::list<Common::FTDS::String>& lines)
	{
		if (lines.empty())
			return;
		for (const Common::FTDS::String& line : lines)
			Stacks().DataBuffer.push_back(line);
		if (!Stacks().ItemCounts.empty())
			++Stacks().ItemCounts.back();
	}

	/// @brief Writes a named vector3 value in the engine's .chunk text format.
	/// @param ofs Output stream receiving the serialized data.
	/// @param valName Key written before the serialized value.
	/// @param vec3 Three-dimensional vector read or written.
	/// @note Writes to the supplied stream at its current position.
	void FileIOHelper::SaveVector3(std::ofstream& ofs, const Common::FTDS::String& valName, const Math::FTVector3& vec3)
	{
		Common::FTDS::String itemTitle = mItemIdent + valName + "[Vector3]" + "\n";
		Common::FTDS::String item	   = mItemIdent +
			"(" + std::to_string(vec3.x).c_str() + "," + std::to_string(vec3.y).c_str() + "," + std::to_string(vec3.z).c_str() + ")";
		Stacks().DataBuffer.push_back(itemTitle + item);
		++Stacks().ItemCounts.back();
	}

	/// @brief Writes a named vector2 value in the engine's .chunk text format.
	/// @param ofs Output stream receiving the serialized data.
	/// @param valName Key written before the serialized value.
	/// @param vec2 Two-dimensional vector read or written.
	/// @note Writes to the supplied stream at its current position.
	void FileIOHelper::SaveVector2(std::ofstream& ofs, const Common::FTDS::String& valName, const Math::FTVector2& vec2)
	{
		Common::FTDS::String itemTitle = mItemIdent + valName + "[Vector2]" + "\n";
		Common::FTDS::String item	   = mItemIdent + "(" + std::to_string(vec2.x).c_str() + "," + std::to_string(vec2.y).c_str() + ")";
		Stacks().DataBuffer.push_back(itemTitle + item);
		++Stacks().ItemCounts.back();
	}

	/// @brief Writes a named vector4 value in the engine's .chunk text format.
	/// @param ofs Output stream receiving the serialized data.
	/// @param valName Key written before the serialized value.
	/// @param vec4 Four-dimensional vector read or written.
	/// @note Writes to the supplied stream at its current position.
	void FileIOHelper::SaveVector4(std::ofstream& ofs, const Common::FTDS::String& valName, const Math::FTVector4& vec4)
	{
		Common::FTDS::String itemTitle = mItemIdent + valName + "[Vector4]" + "\n";
		Common::FTDS::String item =
			mItemIdent +
			"(" +
			std::to_string(vec4.x).c_str() + "," + std::to_string(vec4.y).c_str() +
			std::to_string(vec4.z).c_str() + "," + std::to_string(vec4.w).c_str() +
			")";
		Stacks().DataBuffer.push_back(itemTitle + item);
		++Stacks().ItemCounts.back();
	}

	/// @brief Writes a named int value in the engine's .chunk text format.
	/// @param ofs Output stream receiving the serialized data.
	/// @param valName Key written before the serialized value.
	/// @param intVal Integer value read, written, or edited.
	/// @note Writes to the supplied stream at its current position.
	void FileIOHelper::SaveInt(std::ofstream& ofs, const Common::FTDS::String& valName, const int& intVal)
	{
		Common::FTDS::String itemTitle = mItemIdent + valName + "[int]" + "\n";
		Common::FTDS::String item	   = mItemIdent + std::to_string(intVal).c_str();
		Stacks().DataBuffer.push_back(itemTitle + item);
		++Stacks().ItemCounts.back();
	}

	/// @brief Writes a named unsigned int value in the engine's .chunk text format.
	/// @param ofs Output stream receiving the serialized data.
	/// @param valName Key written before the serialized value.
	/// @param intVal Integer value read, written, or edited.
	/// @note Writes to the supplied stream at its current position.
	void FileIOHelper::SaveUnsignedInt(std::ofstream& ofs, const Common::FTDS::String& valName, const unsigned int& intVal)
	{
		Common::FTDS::String itemTitle = mItemIdent + valName + "[unsigned int]" + "\n";
		Common::FTDS::String item	   = mItemIdent + std::to_string(intVal).c_str();
		Stacks().DataBuffer.push_back(itemTitle + item);
		++Stacks().ItemCounts.back();
	}

	/// @brief Writes a named size value in the engine's .chunk text format.
	/// @param ofs Output stream receiving the serialized data.
	/// @param valName Key written before the serialized value.
	/// @param sizeVal Size value read or written.
	/// @note Writes to the supplied stream at its current position.
	void FileIOHelper::SaveSize(std::ofstream& ofs, const Common::FTDS::String& valName, const size_t& sizeVal)
	{
		Common::FTDS::String itemTitle = mItemIdent + valName + "[size]" + "\n";
		Common::FTDS::String item	   = mItemIdent + std::to_string(sizeVal).c_str();
		Stacks().DataBuffer.push_back(itemTitle + item);
		++Stacks().ItemCounts.back();
	}

	/// @brief Writes a named float value in the engine's .chunk text format.
	/// @param ofs Output stream receiving the serialized data.
	/// @param valName Key written before the serialized value.
	/// @param floatVal Floating-point value read, written, or edited.
	/// @note Writes to the supplied stream at its current position.
	void FileIOHelper::SaveFloat(std::ofstream& ofs, const Common::FTDS::String& valName, const float& floatVal)
	{
		Common::FTDS::String itemTitle = mItemIdent + valName + "[float]" + "\n";
		Common::FTDS::String item	   = mItemIdent + std::to_string(floatVal).c_str();
		Stacks().DataBuffer.push_back(itemTitle + item);
		++Stacks().ItemCounts.back();
	}

	/// @brief Writes a named string value in the engine's .chunk text format.
	/// @param ofs Output stream receiving the serialized data.
	/// @param valName Key written before the serialized value.
	/// @param strVal String value read or written.
	/// @note Writes to the supplied stream at its current position.
	void FileIOHelper::SaveString(std::ofstream& ofs, Common::FTDS::String& valName, const Common::FTDS::String& strVal)
	{
		Common::FTDS::String itemTitle = mItemIdent + valName + "[string]" + "\n";
		Common::FTDS::String item	   = mItemIdent + strVal;
		Stacks().DataBuffer.push_back(itemTitle + item);
		++Stacks().ItemCounts.back();
	}

	/// @brief Writes a named string value in the engine's .chunk text format.
	/// @param ofs Output stream receiving the serialized data.
	/// @param valName Key written before the serialized value.
	/// @param strVal String value read or written.
	/// @note Writes to the supplied stream at its current position.
	void FileIOHelper::SaveString(std::ofstream& ofs, const char* valName, const Common::FTDS::String& strVal)
	{
		Common::FTDS::String itemTitle = mItemIdent + valName + "[string]" + "\n";
		Common::FTDS::String item	   = mItemIdent + strVal.C_Str();
		Stacks().DataBuffer.push_back(itemTitle + item);
		++Stacks().ItemCounts.back();
	}

	/// @brief Writes a named string value in the engine's .chunk text format.
	/// @param ofs Output stream receiving the serialized data.
	/// @param valName Key written before the serialized value.
	/// @param strVal String value read or written.
	/// @note Writes to the supplied stream at its current position.
	void FileIOHelper::SaveString(std::ofstream& ofs, const char* valName, const Common::FTDS::String* strVal)
	{
		Common::FTDS::String itemTitle = mItemIdent + valName + "[string]" + "\n";
		Common::FTDS::String item	   = mItemIdent + strVal->C_Str();
		Stacks().DataBuffer.push_back(itemTitle + item);
		++Stacks().ItemCounts.back();
	}

	/// @brief Writes a named string value in the engine's .chunk text format.
	/// @param ofs Output stream receiving the serialized data.
	/// @param valName Key written before the serialized value.
	/// @param strVal String value read or written.
	/// @note Writes to the supplied stream at its current position.
	void FileIOHelper::SaveString(std::ofstream& ofs, const char* valName, const char* strVal)
	{
		Common::FTDS::String itemTitle = mItemIdent + valName + "[string]" + "\n";
		Common::FTDS::String item	   = mItemIdent + strVal;
		Stacks().DataBuffer.push_back(itemTitle + item);
		++Stacks().ItemCounts.back();
	}

	/// @brief Writes a named bool value in the engine's .chunk text format.
	/// @param ofs Output stream receiving the serialized data.
	/// @param valName Key written before the serialized value.
	/// @param boolVal Boolean value to serialize or convert.
	/// @note Writes to the supplied stream at its current position.
	void FileIOHelper::SaveBool(std::ofstream& ofs, const Common::FTDS::String& valName, const bool& boolVal)
	{
		Common::FTDS::String itemTitle = mItemIdent + valName + "[bool]" + "\n";
		Common::FTDS::String item	   = mItemIdent + ToString(boolVal);
		Stacks().DataBuffer.push_back(itemTitle + item);
		++Stacks().ItemCounts.back();
	}

	/// @brief Returns the line used by this file iohelper.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @param str Text used by the operation.
	/// @param delimiter Character that terminates the input line.
	/// @return Current value of the line flag.
	bool FileIOHelper::GetLine(std::ifstream& ifs, Common::FTDS::String& str, char delimiter)
	{
		if (ifs.fail())
			return false;

		// Read once. Seeking back to tellg() in text mode resumes mid-line.
		str.Clear();
		char ch	 = '\0';
		bool any = false;
		while (ifs.get(ch))
		{
			if (ch == '\r')
				continue;
			if (ch == delimiter)
				break;
			str.PushBack(ch);
			any = true;
		}

		return any && str.Data();
	}

	void FileIOHelper::EndBufferedLoad(std::ifstream& ifs)
	{
		// #region agent log
		{
			StreamPacks* state = FindPacks(ifs);
			std::string	 data   = "{\"hadState\":";
			data += state ? "true" : "false";
			data += ",\"stackSize\":";
			data += state ? std::to_string(state->Stack.size()) : "0";
			data += "}";
			AgentDebugLog588014("A", "FileIOHelper.cpp:EndBufferedLoad", "detach", data.c_str());
		}
		// #endregion
		DetachStreamPacks(ifs);
	}

	void FileIOHelper::DiscardOpenBufferedPack(std::ifstream& ifs, bool collapseFinishedParents)
	{
		StreamPacks* state = FindPacks(ifs);
		if (!state || state->Stack.empty())
			return;

		// #region agent log
		{
			std::string data = "{\"top\":\"";
			const char* top = state->Stack.back()->Name.C_Str();
			data += top ? top : "";
			data += "\",\"stackSize\":";
			data += std::to_string(state->Stack.size());
			data += ",\"collapseParents\":";
			data += collapseFinishedParents ? "true" : "false";
			data += "}";
			AgentDebugLogAcea32("D", "FileIOHelper.cpp:DiscardOpenBufferedPack", "pop", data.c_str());
		}
		// #endregion
		DiscardPackTree(state->Stack.back());
		state->Stack.pop_back();
		if (state->Stack.empty())
		{
			DetachStreamPacks(ifs);
			return;
		}
		if (collapseFinishedParents)
			PopFinishedPacks(ifs);
	}

	void FileIOHelper::DiscardOpenBufferedPackNamed(std::ifstream& ifs, const Common::FTDS::String& name)
	{
		StreamPacks* state = FindPacks(ifs);
		if (!state || state->Stack.empty())
			return;
		if (!FieldKeyMatches(state->Stack.back()->Name, name))
			return;
		DiscardOpenBufferedPack(ifs, true);
	}

	void FileIOHelper::ReleaseAllBufferedLoads()
	{
		ReleaseLoadPacks();
	}

	void FileIOHelper::ReleaseSaveBuffers()
	{
		delete gChunkSaveStacks;
		gChunkSaveStacks = nullptr;
		mDataPackIdent = 0;
		mItemIdent.ReleaseStorageForShutdown();
	}
} // namespace Common

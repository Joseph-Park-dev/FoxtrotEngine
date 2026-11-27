#pragma once
#include "FTDS/Static/Array.h"

#include "FTDS/Static/Record.h"
#include "FTDS/Static/FTString.h"
#include "Debugging/DebugFuncs.h"
#include "FTMath.h"

#include <cstdint>
#include <type_traits>

namespace Common
{
	namespace FTDS
	{
		/// @brief Computes a 64-bit FNV-1a hash of null-terminated text.
		/// @param str Text used by the operation.
		/// @return 64-bit FNV-1a hash value.
		inline uint64_t GenerateHash_fnv1a_64(const char* str)
		{
			const uint64_t FNV_PRIME	= 0x100000001b3;
			const uint64_t OFFSET_BASIS = 0xcbf29ce484222325;

			uint64_t hash = OFFSET_BASIS;

			while (*str)
			{
				hash ^= (uint8_t)*str++;
				hash *= FNV_PRIME;
			}

			return hash;
		}

		// Simple HashFunction using modular operator.
		/// @brief Maps a string hash into the available table slots.
		/// @param key Lookup key identifying the stored entry.
		/// @param arrSize Number of available hash-table slots; must be nonzero.
		/// @return Slot index in [0, arrSize).
		/// @pre arrSize must be nonzero.
		inline size_t HashFunction(const char* key, size_t arrSize)
		{
			return GenerateHash_fnv1a_64(key) % arrSize;
		}

		/// @brief Mixes a 64-bit integer identity into a hash value.
		/// @param key Integer identity to hash.
		/// @return 64-bit hash value.
		inline uint64_t GenerateHash_uint64(uint64_t key)
		{
			key += 0x9e3779b97f4a7c15ULL;
			key = (key ^ (key >> 30)) * 0xbf58476d1ce4e5b9ULL;
			key = (key ^ (key >> 27)) * 0x94d049bb133111ebULL;
			key ^= key >> 31;
			return key;
		}

		/// @brief Maps an integer identity into the available table slots.
		/// @param key Integer identity identifying the stored entry.
		/// @param arrSize Number of available hash-table slots; must be nonzero.
		/// @return Slot index in [0, arrSize).
		/// @pre arrSize must be nonzero.
		inline size_t HashFunction(uint64_t key, size_t arrSize)
		{
			return static_cast<size_t>(GenerateHash_uint64(key) % arrSize);
		}

		/// @brief Selects keys that share one integer identity.
		/// Integers, enums, and pointers other than C strings qualify.
		/// FTDS::String, char*, and const char* stay on the text path.
		template <typename Key>
		struct IntegerIdentityKey
		{
			using Decayed				 = std::decay_t<Key>;
			static constexpr bool value = !std::is_same_v<Decayed, String> &&
										  !std::is_same_v<Decayed, char*> &&
										  !std::is_same_v<Decayed, const char*> &&
										  (std::is_integral_v<Decayed> || std::is_enum_v<Decayed> || std::is_pointer_v<Decayed>);
		};

		/// @brief Converts an integer, enum, or pointer into its 64-bit identity.
		/// @param key Lookup key identifying the stored entry.
		/// @return Unsigned integer used as the map key. Pointers contribute their address.
		template <typename Key>
		inline uint64_t IntegerIdentity(Key key)
		{
			using Decayed = std::decay_t<Key>;
			if constexpr (std::is_pointer_v<Decayed>)
				return static_cast<uint64_t>(reinterpret_cast<uintptr_t>(key));
			else
				return static_cast<uint64_t>(key);
		}

		// Sum the ASCII code numbers from the alphabets of the key.
		/// @brief Computes a numeric key from the character codes in the supplied text.
		/// @param key Lookup key identifying the stored entry.
		/// @return A numeric key from the character codes in the supplied text.
		inline size_t Transform(const char* key)
		{
			size_t number = 0;
			while (*key)
				number += (*key++);
			return number;
		}
	} // namespace FTDS

	namespace FTDS
	{
		template <typename TYPE>
		class HashMap : public FTDS::Array<FTDS::Record<TYPE>*>
		{
		public:
			/// @brief Adds a keyed or positioned element to the container.
			/// @param key Integer, enum, or non-text pointer identifying the stored entry.
			/// @param value Value to assign, insert, or process.
			/// @note A second insert of the same identity replaces the stored value and leaves the previous pointer alive.
			template <typename Key>
			std::enable_if_t<IntegerIdentityKey<Key>::value> Insert(Key key, TYPE value)
			{
				this->InsertIdentity(FTDS::IntegerIdentity(key), value);
			}

			/// @brief Adds a keyed or positioned element to the container.
			/// @param key Lookup key identifying the stored entry.
			/// @param value Value to assign, insert, or process.
			/// @note A second insert of the same text replaces the stored value.
			void Insert(Common::FTDS::String key, TYPE value)
			{
				assert(0 < this->Capacity());

				size_t hashVal = FTDS::HashFunction(key.C_Str(), this->Capacity());
				size_t vacant  = 0;
				size_t found   = FindSlot(hashVal, vacant, [&](Record<TYPE>* rec) { return rec->Equal(key.C_Str()); });
				if (found < this->Capacity())
				{
					this->mData[found]->Value() = value;
					return;
				}
				if (vacant >= this->Capacity())
				{
					Common::Debug::LogError(__LINE__, __FILE__, "HashMap is full");
					return;
				}
				this->mData[vacant] = DBG_NEW Record<TYPE>(key, value);
				++mSize;
			}

			/// @brief Retrieves the element or record selected by an integer identity.
			/// @param key Integer, enum, or non-text pointer identifying the stored entry.
			/// @return Borrowed record for the key, or nullptr when the lookup fails.
			template <typename Key>
			std::enable_if_t<IntegerIdentityKey<Key>::value, FTDS::Record<TYPE>*> At(Key key)
			{
				if (this->Capacity() < 1)
					return nullptr;

				uint64_t identity = FTDS::IntegerIdentity(key);
				size_t	 hashVal  = FTDS::HashFunction(identity, this->Capacity());
				size_t	 vacant	  = 0;
				size_t	 found	  = FindSlot(hashVal, vacant, [&](Record<TYPE>* rec) { return rec->Equal(identity); });
				if (found >= this->Capacity())
					return nullptr;
				return this->mData[found];
			}

			/// @brief Retrieves the element or record selected by an index or key.
			/// @param key Lookup key identifying the stored entry.
			/// @return Borrowed record for the key, or nullptr when the lookup fails.
			FTDS::Record<TYPE>* At(const Common::FTDS::String&& key)
			{
				return this->At(key.C_Str());
			}

			/// @brief Retrieves the element or record selected by an index or key.
			/// @param key Lookup key identifying the stored entry.
			/// @return Borrowed record for the key, or nullptr when the lookup fails.
			FTDS::Record<TYPE>* At(const Common::FTDS::String& key)
			{
				return this->At(key.C_Str());
			}

			/// @brief Retrieves the element or record selected by an index or key.
			/// @param key Lookup key identifying the stored entry.
			/// @return Borrowed record for the key, or nullptr when the lookup fails.
			FTDS::Record<TYPE>* At(const char*&& key)
			{
				if (!key || this->Capacity() < 1)
					return nullptr;

				size_t hashVal = FTDS::HashFunction(key, this->Capacity());
				size_t vacant  = 0;
				size_t found   = FindSlot(hashVal, vacant, [&](Record<TYPE>* rec) { return rec->Equal(key); });
				if (found >= this->Capacity())
					return nullptr;
				return this->mData[found];
			}

			/// @brief Removes the record stored for an integer identity.
			/// @param key Integer, enum, or non-text pointer identifying the stored entry.
			/// @note Deletes the record node only. A pointer value stays the caller's to free.
			template <typename Key>
			std::enable_if_t<IntegerIdentityKey<Key>::value> Erase(Key key)
			{
				if (this->Capacity() < 1 || mSize < 1)
					return;

				uint64_t identity = FTDS::IntegerIdentity(key);
				size_t	 hashVal  = FTDS::HashFunction(identity, this->Capacity());
				size_t	 vacant	  = 0;
				size_t	 found	  = FindSlot(hashVal, vacant, [&](Record<TYPE>* rec) { return rec->Equal(identity); });
				if (found >= this->Capacity())
					return;

				delete this->mData[found];
				this->mData[found] = nullptr;
				--mSize;
			}

			/// @brief Removes the element selected by the supplied index or key.
			/// @param key Lookup key identifying the stored entry.
			/// @note Releasing container storage does not implicitly delete objects held through raw pointer values.
			void Erase(const char* key)
			{
				if (!key || this->Capacity() < 1 || mSize < 1)
					return;

				for (size_t i = 0; i < this->Capacity(); ++i)
				{
					Record<TYPE>* node = this->mData[i];
					if (!node || !node->Equal(key))
						continue;

					delete node;
					this->mData[i] = nullptr;
					--mSize;
					return;
				}
			}

		public:
			/// @brief Invokes the callback on occupied record slots.
			/// @param unaryOp Callback invoked for each visited entry.
			template <class UnaryOperation>
			void IterateAllNodes(
				UnaryOperation&& unaryOp)
			{
				if (this->mSize < 1)
					return;

				for (size_t i = 0; i < this->Capacity(); ++i)
				{
					if (this->mData[i])
					{
						unaryOp(this->mData[i]);
					}
				}
			}

			/// @brief Invokes the callback on values in occupied record slots.
			/// @param unaryOp Callback invoked for each visited entry.
			template <class UnaryOperation>
			void IterateAllValues(
				UnaryOperation&& unaryOp)
			{
				if (this->mSize < 1)
					return;

				for (size_t i = 0; i < this->Capacity(); ++i)
				{
					if (this->mData)
					{
						if (this->mData[i])
							unaryOp(this->mData[i]->Value());
					}
				}
			}

			// Clear the linked nodes inside the array data.
			/// @brief Resets the logical contents and releases or reinitializes storage as defined by the container.
			/// @note Releasing container storage does not implicitly delete objects held through raw pointer values.
			void Clear() override
			{
				if (mSize < 1)
					return;
				IterateAllNodes([&](Record<TYPE>*& node) {
					if (node)
					{
						delete node;
						node = nullptr;
					}
				});
				mSize = 0;
			}

		public:
			/// @brief Returns the size used by this hash map.
			/// @return Borrowed access to the size.
			const size_t& GetSize() { return mSize; }
			/// @brief Tests whether the container has no logical elements.
			/// @return True when the container has no logical elements; otherwise false.
			bool		  IsEmpty() const { return mSize == 0; }
			/// @brief Tests whether occupied storage has reached the capacity.
			/// @return True when occupied storage has reached the capacity; otherwise false.
			bool		  IsFull() const { return this->mCapacity <= mSize; }

		public:
			/// @brief Initializes an empty keyed record table.
			HashMap()
				: FTDS::Array<Record<TYPE>*>()
				, mSize(0)
			{
			}

			/// @brief Initializes an empty keyed record table.
			/// @param capacity Initial number of element slots to allocate.
			HashMap(size_t capacity)
				: FTDS::Array<Record<TYPE>*>(capacity)
				, mSize(0)
			{
			}

			// Auto deletion of the RecordNodes inside each slot.
			/// @brief Releases the resources managed by this instance during destruction.
			~HashMap() override
			{
				Clear();
			}

			HashMap(std::initializer_list<std::pair<const char*, TYPE>> entries)
				: FTDS::Array<Record<TYPE>*>(entries.size())
				, mSize(0)
			{
				for (const auto& entry : entries)
					Insert(entry.first, entry.second);
			}

		private:
			/// @brief Inserts an integer identity or replaces the value already stored for it.
			/// @param identity 64-bit key shared by integers, enums, and pointer addresses.
			/// @param value Value to assign, insert, or process.
			void InsertIdentity(uint64_t identity, TYPE value)
			{
				assert(0 < this->Capacity());

				size_t hashVal = FTDS::HashFunction(identity, this->Capacity());
				size_t vacant  = 0;
				size_t found   = FindSlot(hashVal, vacant, [&](Record<TYPE>* rec) { return rec->Equal(identity); });
				if (found < this->Capacity())
				{
					this->mData[found]->Value() = value;
					return;
				}
				if (vacant >= this->Capacity())
				{
					Common::Debug::LogError(__LINE__, __FILE__, "HashMap is full");
					return;
				}
				this->mData[vacant] = DBG_NEW Record<TYPE>(identity, value);
				++mSize;
			}

			/// @brief Walks the home slot and the quadratic probe.
			/// @param hashVal Home slot produced by the key hash.
			/// @param vacant Receives the first empty slot visited, or Capacity() when the probe has none.
			/// @param match Predicate that reports whether a stored record has the requested key.
			/// @return Index of the matching record, or Capacity() when the probe does not find one.
			template <class Match>
			size_t FindSlot(size_t hashVal, size_t& vacant, Match&& match)
			{
				vacant = this->Capacity();

				auto visit = [&](size_t index) -> bool {
					Record<TYPE>* rec = this->mData[index];
					if (!rec)
					{
						if (vacant == this->Capacity())
							vacant = index;
						return false;
					}
					return match(rec);
				};

				if (visit(hashVal))
					return hashVal;

				size_t pow2 = Math::NextPowerOf2(static_cast<int>(this->Capacity()));
				for (size_t i = 1; i <= pow2; ++i)
				{
					size_t qIndex = (hashVal + (i + i * i) / 2) % pow2;
					if (qIndex >= this->Capacity())
						continue;
					if (visit(qIndex))
						return qIndex;
				}
				return this->Capacity();
			}

			size_t mSize;
		};

		/// @brief Deletes owned pointer entries and clears or releases the map.
		/// @param map Map whose pointer entries are processed.
		/// @note Releasing container storage does not implicitly delete objects held through raw pointer values.
		template <class TYPE>
		void Safe_Delete_Map(Common::FTDS::HashMap<TYPE*>*& map)
		{
			for (auto iter = map->Begin(); iter != map->End(); ++iter)
			{
				delete (*iter);
				*iter = nullptr;
			}
			delete map;
			map = nullptr;
		}
	} // namespace FTDS

	// For making an obsolete HashChainMap
	//// Traverse throught the linked list inside a slot.
	// for (RecordNode<TYPE>* p = this->mData[hashVal]; p != nullptr; p = p->GetLink())
	//{
	//	// Is there any nodes with the same key?
	//	if (p->Equal(key))
	//	{
	//		// Abort insertion.
	//		Common::FTDS::String msg("Duplicated key: ");
	//		msg.Append(key);
	//		Common::Debug::LogError(__LINE__, __FILE__, msg.C_Str());
	//		return;
	//	}
	// }
} // namespace Common

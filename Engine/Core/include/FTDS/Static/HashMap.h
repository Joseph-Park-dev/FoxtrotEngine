#pragma once
#include "FTDS/Static/Array.h"

#include "FTDS/Static/Record.h"
#include "FTDS/Static/FTString.h"
#include "Debugging/DebugFuncs.h"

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

		/// @brief Computes a 64-bit FNV-1a hash of an integer's bytes (little-endian order).
		/// @param value Integer to hash. Its width (sizeof(T)) is part of the hash.
		/// @param seed Starting state; pass a previous hash to chain multiple values.
		/// @return 64-bit FNV-1a hash value.
		template <typename T, std::enable_if_t<std::is_integral_v<T>, int> = 0>
		uint64_t GenerateHash_fnv1a_64(T value, uint64_t seed = 0xcbf29ce484222325)
		{
			const uint64_t FNV_PRIME = 0x100000001b3;

			const uint64_t v	= static_cast<uint64_t>(value);
			uint64_t	   hash = seed;

			for (size_t i = 0; i < sizeof(T); ++i)
			{
				hash ^= static_cast<uint8_t>((v >> (i * 8)) & 0xFF); // low byte first
				hash *= FNV_PRIME;
			}

			return hash;
		}

		/// @brief Computes a 64-bit FNV-1a hash of a Common::FTDS::String.
		/// @param str Text used by the operation.
		/// @return 64-bit FNV-1a hash value.
		inline uint64_t GenerateHash_fnv1a_64(const Common::FTDS::String& str)
		{
			return GenerateHash_fnv1a_64(str.C_Str());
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

		/// @brief Maps an integer identity into the available table slots.
		/// @param key Integer identity identifying the stored entry.
		/// @param arrSize Number of available hash-table slots; must be nonzero.
		/// @return Slot index in [0, arrSize).
		/// @pre arrSize must be nonzero.
		inline size_t HashFunction(uint64_t key, size_t arrSize)
		{
			return static_cast<size_t>(GenerateHash_fnv1a_64(key) % arrSize);
		}
	} // namespace FTDS

	namespace FTDS
	{
		template <typename KEY, typename VALUE>
		class HashMap : public FTDS::Array<FTDS::Record<KEY, VALUE>*>
		{
		public:
			/// @brief Adds a keyed element to the container.
			/// @param key Lookup key identifying the stored entry.
			/// @param value Value to assign, insert, or process.
			/// @note A second insert of the same key replaces the stored value.
			void Insert(const KEY& key, VALUE value)
			{
				assert(0 < this->Capacity());

				const size_t capacity = this->mCapacity;
				const size_t mask	  = capacity - 1;
				size_t		 index	  = this->Home(FTDS::GenerateHash_fnv1a_64(key));

				for (size_t n = 0; n < capacity; ++n)
				{
					if (this->mData[index] == nullptr)
					{
						this->mData[index] = DBG_NEW Record<KEY, VALUE>(key, value);
						++mSize;
						return;
					}
					if (this->mData[index]->Equal(key))
					{
						this->mData[index]->Value() = value;
						return;
					}
					index = (index + 1) & mask;
				}

				Common::Debug::LogError(__LINE__, __FILE__, "HashMap is full");
			}

			/// @brief Adds a string-keyed element to the container from a C-string.
			/// @param key Lookup key identifying the stored entry.
			/// @param value Value to assign, insert, or process.
			/// @note A second insert of the same text replaces the stored value.
			template <typename K = KEY, std::enable_if_t<std::is_same_v<K, Common::FTDS::String>, int> = 0>
			void Insert(const char* key, VALUE value)
			{
				assert(0 < this->Capacity());
				if (!key)
					return;

				const size_t capacity = this->mCapacity;
				const size_t mask	  = capacity - 1;
				size_t		 index	  = this->Home(FTDS::GenerateHash_fnv1a_64(key));

				for (size_t n = 0; n < capacity; ++n)
				{
					if (this->mData[index] == nullptr)
					{
						this->mData[index] = DBG_NEW Record<KEY, VALUE>(key, value);
						++mSize;
						return;
					}
					if (this->mData[index]->Equal(key))
					{
						this->mData[index]->Value() = value;
						return;
					}
					index = (index + 1) & mask;
				}

				Common::Debug::LogError(__LINE__, __FILE__, "HashMap is full");
			}

			/// @brief Retrieves the record selected by the supplied key.
			/// @param key Lookup key identifying the stored entry.
			/// @return Borrowed record for the key, or nullptr when the lookup fails.
			FTDS::Record<KEY, VALUE>* At(const KEY& key)
			{
				if (this->Capacity() < 1)
					return nullptr;

				const size_t capacity = this->mCapacity;
				const size_t mask	  = capacity - 1;
				size_t		 index	  = this->Home(FTDS::GenerateHash_fnv1a_64(key));

				for (size_t n = 0; n < capacity; ++n)
				{
					if (this->mData[index] == nullptr)
						return nullptr;
					if (this->mData[index]->Equal(key))
						return this->mData[index];
					index = (index + 1) & mask;
				}
				return nullptr;
			}

			/// @brief Retrieves the record selected by the supplied C-string key.
			/// @param key Lookup key identifying the stored entry.
			/// @return Borrowed record for the key, or nullptr when the lookup fails.
			template <typename K = KEY, std::enable_if_t<std::is_same_v<K, Common::FTDS::String>, int> = 0>
			FTDS::Record<KEY, VALUE>* At(const char* key)
			{
				if (!key || this->Capacity() < 1)
					return nullptr;

				const size_t capacity = this->mCapacity;
				const size_t mask	  = capacity - 1;
				size_t		 index	  = this->Home(FTDS::GenerateHash_fnv1a_64(key));

				for (size_t n = 0; n < capacity; ++n)
				{
					if (this->mData[index] == nullptr)
						return nullptr;
					if (this->mData[index]->Equal(key))
						return this->mData[index];
					index = (index + 1) & mask;
				}
				return nullptr;
			}

			/// @brief Removes the record selected by the supplied key.
			/// @param key Lookup key identifying the stored entry.
			/// @note Releasing container storage does not implicitly delete objects held through raw pointer values.
			void Erase(const KEY& key)
			{
				if (this->Capacity() < 1 || mSize < 1)
					return;

				const size_t capacity = this->mCapacity;
				const size_t mask	  = capacity - 1;
				size_t		 index	  = this->Home(FTDS::GenerateHash_fnv1a_64(key));

				for (size_t n = 0; n < capacity; ++n)
				{
					if (this->mData[index] == nullptr)
						return;
					if (this->mData[index]->Equal(key))
					{
						this->RemoveAt(index);
						return;
					}
					index = (index + 1) & mask;
				}
			}

			/// @brief Removes the record selected by the supplied C-string key.
			/// @param key Lookup key identifying the stored entry.
			/// @note Releasing container storage does not implicitly delete objects held through raw pointer values.
			template <typename K = KEY, std::enable_if_t<std::is_same_v<K, Common::FTDS::String>, int> = 0>
			void Erase(const char* key)
			{
				if (!key || this->Capacity() < 1 || mSize < 1)
					return;

				const size_t capacity = this->mCapacity;
				const size_t mask	  = capacity - 1;
				size_t		 index	  = this->Home(FTDS::GenerateHash_fnv1a_64(key));

				for (size_t n = 0; n < capacity; ++n)
				{
					if (this->mData[index] == nullptr)
						return;
					if (this->mData[index]->Equal(key))
					{
						this->RemoveAt(index);
						return;
					}
					index = (index + 1) & mask;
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
						unaryOp(this->mData[i]);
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
					if (this->mData[i])
						unaryOp(this->mData[i]->Value());
				}
			}

			// Clear the linked nodes inside the array data.
			/// @brief Resets the logical contents and releases or reinitializes storage as defined by the container.
			/// @note Releasing container storage does not implicitly delete objects held through raw pointer values.
			void Clear() override
			{
				if (this->Capacity() < 1)
					return;

				for (size_t i = 0; i < this->Capacity(); ++i)
				{
					delete this->mData[i];
					this->mData[i] = nullptr;
				}
				mSize = 0;
			}

		public:
			/// @brief Returns the size used by this hash map.
			/// @return Borrowed access to the size.
			const size_t& GetSize() { return mSize; }
			/// @brief Tests whether the container has no logical elements.
			/// @return True when the container has no logical elements; otherwise false.
			bool IsEmpty() const { return mSize == 0; }
			/// @brief Tests whether occupied storage has reached the capacity.
			/// @return True when occupied storage has reached the capacity; otherwise false.
			bool IsFull() const { return this->mCapacity <= mSize; }

		public:
			/// @brief Initializes an empty keyed record table.
			HashMap()
				: FTDS::Array<Record<KEY, VALUE>*>()
				, mSize(0)
			{
			}

			/// @brief Initializes an empty keyed record table.
			/// @param capacity Initial number of element slots to allocate.
			HashMap(size_t capacity)
				: FTDS::Array<Record<KEY, VALUE>*>()
				, mSize(0)
			{
				if (0 < capacity)
					this->Reserve(capacity);
			}

			// Auto deletion of the RecordNodes inside each slot.
			/// @brief Releases the resources managed by this instance during destruction.
			~HashMap() override
			{
				Clear();
			}

			HashMap(std::initializer_list<std::pair<KEY, VALUE>> entries)
				: FTDS::Array<Record<KEY, VALUE>*>()
				, mSize(0)
			{
				if (0 < entries.size())
					this->Reserve(entries.size());
				for (const auto& entry : entries)
					Insert(entry.first, entry.second);
			}

			template <typename K = KEY, std::enable_if_t<std::is_same_v<K, Common::FTDS::String>, int> = 0>
			HashMap(std::initializer_list<std::pair<const char*, VALUE>> entries)
				: FTDS::Array<Record<KEY, VALUE>*>()
				, mSize(0)
			{
				if (0 < entries.size())
					this->Reserve(entries.size());
				for (const auto& entry : entries)
					Insert(entry.first, entry.second);
			}

		protected:
			/// @brief Reallocates a power-of-two slot count.
			/// @param newCap Requested minimum number of backing-storage slots.
			/// @note Reallocation invalidates pointers, references, and iterators into the old storage.
			void ReAllocateMem(size_t newCap) override
			{
				const size_t cap = CeilPowerOfTwo(newCap);
				if (cap < 1)
					return;

				FTDS::Array<Record<KEY, VALUE>*>::ReAllocateMem(cap);
			}

		private:
			/// @brief Rounds a slot count up to a power of two so probing can use a bitmask.
			/// @param value Requested slot count.
			/// @return Smallest power of two at least value, or 0 when value is 0.
			static size_t CeilPowerOfTwo(size_t value)
			{
				if (value <= 1)
					return value;

				--value;
				value |= value >> 1;
				value |= value >> 2;
				value |= value >> 4;
				value |= value >> 8;
				value |= value >> 16;
				value |= value >> 32;
				return value + 1;
			}

			/// @brief Maps a hash into the power-of-two table.
			/// @param hash 64-bit hash value.
			/// @return Slot index in [0, Capacity()).
			size_t Home(uint64_t hash) const
			{
				return static_cast<size_t>(hash) & (this->mCapacity - 1);
			}

			/// @brief Deletes the record at an occupied slot and backward-shifts subsequent probe entries.
			/// @param index Occupied slot returned by the probe.
			void RemoveAt(size_t index)
			{
				delete this->mData[index];
				this->mData[index] = nullptr;
				--mSize;

				const size_t mask = this->mCapacity - 1;
				size_t		 hole = index;
				size_t		 curr = (index + 1) & mask;

				while (this->mData[curr] != nullptr)
				{
					const size_t currHome = this->Home(FTDS::GenerateHash_fnv1a_64(this->mData[curr]->Key()));
					const size_t distCurr = (curr - currHome) & mask;
					const size_t distHole = (hole - currHome) & mask;
					if (distHole < distCurr)
					{
						this->mData[hole] = this->mData[curr];
						this->mData[curr] = nullptr;
						hole			  = curr;
					}
					curr = (curr + 1) & mask;
				}
			}

			size_t mSize;
		};

		/// @brief Deletes owned pointer entries and clears or releases the map.
		/// @param map Map whose pointer entries are processed.
		/// @note Releasing container storage does not implicitly delete objects held through raw pointer values.
		template <class KEY, class VALUE>
		void Safe_Delete_Map(Common::FTDS::HashMap<KEY, VALUE*>*& map)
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

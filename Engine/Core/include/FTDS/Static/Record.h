#pragma once
#include "FTDS/Static/FTString.h"

#include <type_traits>

namespace Common
{
	namespace FTDS
	{
		template <typename KEY, typename VALUE>
		class Record
		{
		public:
			/// @brief Compares the stored key with the supplied key.
			/// @param key Lookup key identifying the stored entry.
			/// @return True when the compared values match; otherwise false.
			bool Equal(const KEY& key) const
			{
				if constexpr (std::is_same_v<KEY, String>)
					return mKey.Equal(key.C_Str());
				else
					return mKey == key;
			}

			/// @brief Compares the stored string key with the supplied C-string.
			/// @param key Lookup key identifying the stored entry.
			/// @return True when the compared values match; otherwise false.
			template <typename K = KEY, std::enable_if_t<std::is_same_v<K, String>, int> = 0>
			bool Equal(const char* key) const
			{
				return mKey.Equal(key);
			}

		public:
			/// @brief Exposes the record's stored lookup key.
			/// @return Borrowed access to the key.
			/// @note Changes through the returned reference affect this object's stored state.
			KEY&   Key() { return mKey; }
			/// @brief Exposes the record's stored payload.
			/// @return Borrowed access to the value.
			/// @note Changes through the returned reference affect this object's stored state.
			VALUE& Value() { return mValue; }

			/// @brief Exposes read-only access to the record's stored lookup key.
			/// @return Const reference to the key.
			const KEY&	 Key() const { return mKey; }
			/// @brief Exposes read-only access to the record's stored payload.
			/// @return Const reference to the value.
			const VALUE& Value() const { return mValue; }

		public:
			/// @brief Initializes a lookup key and its associated value.
			/// @param key Lookup key identifying the stored entry.
			/// @param value Value to assign, insert, or process.
			Record(const KEY& key, VALUE value)
				: mKey(key)
				, mValue(value)
			{
			}

			/// @brief Initializes a string lookup key from a C-string and its associated value.
			/// @param key Lookup key identifying the stored entry.
			/// @param value Value to assign, insert, or process.
			template <typename K = KEY, std::enable_if_t<std::is_same_v<K, String>, int> = 0>
			Record(const char* key, VALUE value)
				: mKey(key)
				, mValue(value)
			{
			}

			/// @brief Initializes a default lookup key and its associated value.
			/// @param value Value to assign, insert, or process.
			explicit Record(VALUE value)
				: mKey()
				, mValue(value)
			{
			}

		private:
			KEY	  mKey;
			VALUE mValue;
		};
	} // namespace FTDS
} // namespace Common

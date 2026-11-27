#pragma once
#include "FTDS/Static/FTString.h"

namespace Common
{
	namespace FTDS
	{
		template <typename TYPE>
		class Record
		{
		public:
			/// @brief Compares stored characters or a record key with the supplied text.
			/// @param key Lookup key identifying the stored entry.
			/// @return True when the compared values match; otherwise false.
			bool Equal(String&& key) { return !mIsInteger && mKey.Equal(key.C_Str()); }
			/// @brief Compares stored characters or a record key with the supplied text.
			/// @param key Lookup key identifying the stored entry.
			/// @return True when the compared values match; otherwise false.
			bool Equal(const char* key) { return !mIsInteger && mKey.Equal(std::move(key)); }
			/// @brief Compares an integer-identity record with a 64-bit key.
			/// @param key Integer identity stored for this record.
			/// @return True when this record stores that integer; otherwise false.
			bool Equal(uint64_t key) { return mIsInteger && mIntegerKey == key; }

		public:
			/// @brief Exposes the record's stored lookup key.
			/// @return Borrowed access to the key.
			/// @note Changes through the returned reference affect this object's stored state.
			String& Key() { return mKey; }
			/// @brief Exposes the record's stored payload.
			/// @return Borrowed access to the value.
			/// @note Changes through the returned reference affect this object's stored state.
			TYPE&	Value() { return mValue; }

		public:
			/// @brief Writes this record's fields into the supplied record.
			/// @param rec Record passed to this constructor.
			/// @note This overload assigns to rec and does not initialize this record from rec.
			Record(Record* rec)
			{
				rec->mKey		   = this->mKey;
				rec->mValue		   = this->mValue;
				rec->mIntegerKey   = this->mIntegerKey;
				rec->mIsInteger	   = this->mIsInteger;
			}

			/// @brief Initializes a lookup key and its associated value.
			/// @param key Lookup key identifying the stored entry.
			/// @param value Value to assign, insert, or process.
			Record(String key, TYPE value)
			{
				mKey.Assign(key);
				mValue = value;
			}

			/// @brief Initializes an integer identity and its associated value.
			/// @param key Integer identity stored for this record.
			/// @param value Value to assign, insert, or process.
			Record(uint64_t key, TYPE value)
				: mValue(value)
				, mIntegerKey(key)
				, mIsInteger(true)
			{
			}

		private:
			String	 mKey;
			TYPE	 mValue;
			uint64_t mIntegerKey = 0;
			bool	 mIsInteger	  = false;
		};
	} // namespace FTDS
} // namespace Common

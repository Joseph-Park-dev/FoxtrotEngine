#include "Debugging/DebugMemAlloc.h"
#include "FTDS/Static/HashMap.h"

#include <cstdint>
#include <cstdio>
#include <stdexcept>

static void Require(bool result, const char* message)
{
	if (!result)
		throw std::runtime_error(message);
}

int main()
{
	try
	{
		// 1. String keys: const char* and FTDS::String Insert/At/Erase/overwrite + initializer_list
		{
			Common::FTDS::HashMap<Common::FTDS::String, int> strMap({ { "alpha", 1 }, { "beta", 2 } });
			Require(strMap.GetSize() == 2, "initializer_list did not insert 2 entries");
			Require(strMap.At("alpha") && strMap.At("alpha")->Value() == 1, "const char* lookup missed");

			Common::FTDS::String betaKey("beta");
			Require(strMap.At(betaKey) && strMap.At(betaKey)->Value() == 2, "FTDS::String lookup missed");

			// Duplicate insert overwrites value without increasing size
			strMap.Insert("alpha", 10);
			Require(strMap.GetSize() == 2, "duplicate const char* insert changed size");
			Require(strMap.At("alpha") && strMap.At("alpha")->Value() == 10, "duplicate const char* insert did not overwrite");

			strMap.Insert(betaKey, 20);
			Require(strMap.GetSize() == 2, "duplicate FTDS::String insert changed size");
			Require(strMap.At("beta") && strMap.At("beta")->Value() == 20, "duplicate FTDS::String insert did not overwrite");

			strMap.Erase("alpha");
			Require(strMap.At("alpha") == nullptr, "const char* erase left entry");
			Require(strMap.GetSize() == 1, "const char* erase did not decrement size");

			strMap.Erase(betaKey);
			Require(strMap.At(betaKey) == nullptr && strMap.IsEmpty(), "FTDS::String erase did not empty map");
		}

		// 2. Integral keys: int and uint64_t Insert/At/Erase/overwrite
		{
			Common::FTDS::HashMap<int, int> intMap(8);
			intMap.Insert(4096, 1);
			intMap.Insert(-42, 2);
			intMap.Insert(0, 3);
			Require(intMap.GetSize() == 3, "intMap size mismatch");
			Require(intMap.At(4096) && intMap.At(4096)->Value() == 1, "int lookup 4096 missed");
			Require(intMap.At(-42) && intMap.At(-42)->Value() == 2, "int lookup -42 missed");
			Require(intMap.At(0) && intMap.At(0)->Value() == 3, "int lookup 0 missed");
			Require(intMap.At(4096)->Key() == 4096, "int record key mismatch");

			intMap.Insert(4096, 100);
			Require(intMap.GetSize() == 3 && intMap.At(4096)->Value() == 100, "int duplicate insert failed");

			intMap.Erase(-42);
			Require(intMap.At(-42) == nullptr && intMap.GetSize() == 2, "int erase failed");

			Common::FTDS::HashMap<uint64_t, int> u64Map(8);
			const uint64_t						 bigKey = 0x123456789ABCDEF0ULL;
			u64Map.Insert(bigKey, 77);
			Require(u64Map.At(bigKey) && u64Map.At(bigKey)->Value() == 77, "uint64_t lookup missed");
			u64Map.Erase(bigKey);
			Require(u64Map.At(bigKey) == nullptr && u64Map.IsEmpty(), "uint64_t erase failed");
		}

		// 3. Replace on a full table with pointer values (does not delete old pointer)
		{
			int*								 previous	 = DBG_NEW int(11);
			int*								 replacement = DBG_NEW int(22);
			Common::FTDS::HashMap<int, int*>	 full(1);
			full.Insert(4096, previous);
			full.Insert(4096, replacement);
			Require(full.GetSize() == 1, "replace on a full table added an entry");
			Require(full.At(4096) && full.At(4096)->Value() == replacement, "replace on a full table kept the old value");
			Require(*previous == 11, "replace deleted the previous pointer");
			delete previous;
			delete replacement;
		}

		// 4. Hash collisions and backward-shift Erase with wrap-around
		{
			const size_t					 cap  = 8;
			const size_t					 mask = cap - 1;
			Common::FTDS::HashMap<int, int>	 map(cap);

			// Find 4 distinct int keys whose home slot is (cap - 1) = 7, forcing wrap-around to 0, 1, 2.
			int	   wrapKeys[4] = {};
			size_t found	   = 0;
			for (int k = 1; found < 4 && k < 100000; ++k)
			{
				if ((static_cast<size_t>(Common::FTDS::GenerateHash_fnv1a_64(k)) & mask) == (cap - 1))
					wrapKeys[found++] = k;
			}
			Require(found == 4, "failed to find 4 colliding keys at slot cap-1");

			for (size_t i = 0; i < 4; ++i)
				map.Insert(wrapKeys[i], static_cast<int>(i + 1) * 10);

			// Erase the first key (at slot 7); slots 0, 1, 2 must backward-shift across wrap-around.
			map.Erase(wrapKeys[0]);
			Require(map.At(wrapKeys[0]) == nullptr, "erased wrapKeys[0] still found");
			Require(map.GetSize() == 3, "size after wrap-around erase mismatch");
			for (size_t i = 1; i < 4; ++i)
			{
				auto* rec = map.At(wrapKeys[i]);
				Require(rec && rec->Value() == static_cast<int>(i + 1) * 10,
					"colliding key lost after wrap-around backward-shift erase");
			}

			// Erase middle key in the probe chain and verify remaining keys.
			map.Erase(wrapKeys[2]);
			Require(map.At(wrapKeys[2]) == nullptr && map.GetSize() == 2, "middle wrap erase failed");
			Require(map.At(wrapKeys[1]) && map.At(wrapKeys[1])->Value() == 20, "wrapKeys[1] lost");
			Require(map.At(wrapKeys[3]) && map.At(wrapKeys[3])->Value() == 40, "wrapKeys[3] lost");
		}

		std::puts("PASS hashmap simplification checks");
		return 0;
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		return 1;
	}
}

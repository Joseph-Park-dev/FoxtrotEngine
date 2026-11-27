#include "FTDS/Static/HashMap.h"

#include <cstdint>
#include <fstream>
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
		enum class Sample : unsigned
		{
			Value = 4096
		};

		std::ifstream stream;
		Common::FTDS::HashMap<int> files(4);
		files.Insert(&stream, 5);
		Require(files.At(&stream) && files.At(&stream)->Value() == 5, "ifstream pointer did not round-trip");
		files.Erase(&stream);
		Require(files.At(&stream) == nullptr && files.GetSize() == 0, "ifstream erase left the entry");

		Common::FTDS::HashMap<int> keys(8);
		keys.Insert(4096, 1);
		Require(keys.At(4096) && keys.At(4096)->Value() == 1, "int lookup missed");
		Require(keys.At(Sample::Value) && keys.At(Sample::Value)->Value() == 1, "enum lookup missed");
		Require(keys.At(static_cast<uintptr_t>(4096)) && keys.At(static_cast<uintptr_t>(4096))->Value() == 1,
			"uintptr_t lookup missed");
		keys.Insert("4096", 2);
		Require(keys.At("4096") && keys.At("4096")->Value() == 2, "text key missed");
		Require(keys.At(4096) && keys.At(4096)->Value() == 1, "text key replaced the integer key");
		Require(keys.GetSize() == 2, "text and integer keys collapsed");
		Require(!keys.At(4096)->Key().Equal("4096"), "integer record exposed its key as decimal text");

		wchar_t glyph = 4096;
		Require(keys.At(glyph) && keys.At(glyph)->Value() == 1, "wchar_t lookup missed the int key");
		keys.Insert(static_cast<wchar_t>(65), 3);
		Require(keys.At(65) && keys.At(65)->Value() == 3, "int lookup missed the wchar_t key");

		keys.Erase("4096");
		Require(keys.At("4096") == nullptr && keys.At(4096) && keys.At(4096)->Value() == 1,
			"string erase removed the wrong key");

		int* previous	  = new int(11);
		int* replacement = new int(22);
		Common::FTDS::HashMap<int*> full(1);
		full.Insert(4096, previous);
		full.Insert(4096, replacement);
		Require(full.GetSize() == 1, "replace on a full table added an entry");
		Require(full.At(4096) && full.At(4096)->Value() == replacement, "replace on a full table kept the old value");
		Require(*previous == 11, "replace deleted the previous pointer");
		delete previous;
		delete replacement;

		std::puts("PASS hashmap integer keys");
		return 0;
	}
	catch (const std::exception& error)
	{
		std::fprintf(stderr, "%s\n", error.what());
		return 1;
	}
}

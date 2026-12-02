#include "FileSystem/FileIOHelper.h"

#include <Windows.h>
#include <crtdbg.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <fstream>
#include <string>

namespace
{
	int gFailures = 0;

	void Check(bool condition, const char* message)
	{
		if (condition)
			return;
		std::fprintf(stderr, "FAIL %s\n", message);
		++gFailures;
	}

	void WriteChunk(const std::string& path, const char* text)
	{
		std::ofstream out(path.c_str(), std::ios::binary);
		out << text;
	}

	std::string TempPath(const char* name)
	{
		char directory[MAX_PATH] = {};
		GetTempPathA(MAX_PATH, directory);
		return std::string(directory) + name;
	}

	void Open(const std::string& path, std::ifstream& stream)
	{
		stream.open(path.c_str(), std::ios::binary);
		Check(stream.is_open(), "chunk file did not open");
	}
}

static void LoadCamera(std::ifstream& stream, float& zoom, Math::FTVector3& offset, Math::FTVector3& position, Common::FTDS::String& target, bool zoomFirst)
{
	Common::FTDS::String pack("Camera Data");
	Common::FileIOHelper::BeginDataPackLoad(stream, pack);
	if (zoomFirst)
	{
		Common::FileIOHelper::LoadFloat(stream, "Zoom", zoom);
		Common::FileIOHelper::LoadVector3(stream, "Offset", offset);
		Common::FileIOHelper::LoadVector3(stream, "Position", position);
		Common::FileIOHelper::LoadBasicString(stream, "Target Actor", target);
		return;
	}

	Common::FileIOHelper::LoadVector3(stream, "Position", position);
	Common::FileIOHelper::LoadBasicString(stream, "Target Actor", target);
	Common::FileIOHelper::LoadFloat(stream, "Zoom", zoom);
	Common::FileIOHelper::LoadVector3(stream, "Offset", offset);
}

static void TestCameraSaveOrder()
{
	const std::string path = TempPath("foxtrot-keyed-camera.chunk");
	WriteChunk(
		path,
		"Camera Data<4>\n"
		"\tZoom[float]\n"
		"\t1.250000\n"
		"\tOffset[Vector3]\n"
		"\t(1.000000,2.000000,3.000000)\n"
		"\tPosition[Vector3]\n"
		"\t(4.000000,5.000000,6.000000)\n"
		"\tTarget Actor[string]\n"
		"\tHero\n");

	std::ifstream forward;
	Open(path, forward);
	float zoom = 0.0f;
	Math::FTVector3 offset;
	Math::FTVector3 position;
	Common::FTDS::String target;
	LoadCamera(forward, zoom, offset, position, target, true);

	std::ifstream swapped;
	Open(path, swapped);
	float swappedZoom = 0.0f;
	Math::FTVector3 swappedOffset;
	Math::FTVector3 swappedPosition;
	Common::FTDS::String swappedTarget;
	LoadCamera(swapped, swappedZoom, swappedOffset, swappedPosition, swappedTarget, false);

	Check(zoom == 1.25f && swappedZoom == 1.25f, "camera zoom survives reordered loads");
	Check(offset.x == 1.0f && offset.y == 2.0f && offset.z == 3.0f, "camera offset");
	Check(swappedOffset.x == 1.0f && swappedOffset.y == 2.0f && swappedOffset.z == 3.0f, "reordered camera offset");
	Check(position.x == 4.0f && position.y == 5.0f && position.z == 6.0f, "camera position");
	Check(swappedPosition.x == 4.0f && swappedPosition.y == 5.0f && swappedPosition.z == 6.0f, "reordered camera position");
	Check(target == "Hero" && swappedTarget == "Hero", "camera target survives reordered loads");
}

static bool SameVec(const Math::FTVector3& value, float x, float y, float z)
{
	return value.x == x && value.y == y && value.z == z;
}

static void LoadActorFields(
	std::ifstream& stream,
	bool transformFirst,
	int& child0,
	int& child1,
	int& parentId,
	bool& hasParent,
	bool& active,
	Common::FTDS::String& group,
	int& drawOrder,
	int& id,
	Common::FTDS::String& name,
	Math::FTVector3& localPos,
	Math::FTVector3& worldRot)
{
	Common::FTDS::String properties("Actor Properties");
	Common::FileIOHelper::BeginDataPackLoad(stream, properties);

	Common::FTDS::String childPack("Child List");
	const size_t childCount = Common::FileIOHelper::BeginDataPackLoad(stream, childPack).first;
	Check(childCount == 2, "actor child count");
	Common::FileIOHelper::LoadInt(stream, "0", child0);
	Common::FileIOHelper::LoadInt(stream, "1", child1);

	Common::FTDS::String parentKey("Parent");
	Common::FTDS::String parentType;
	Common::FileIOHelper::CopyUnconsumedFieldType(stream, parentKey, parentType);
	hasParent = parentType.Equal("int");
	if (hasParent)
		Common::FileIOHelper::LoadInt(stream, parentKey, parentId);
	else
	{
		Common::FTDS::String parentText;
		Common::FileIOHelper::LoadBasicString(stream, parentKey, parentText);
		hasParent = parentText.NotEqual("NULL OBJECT");
	}

	Common::FTDS::String transform("Transform");
	auto loadTransform = [&]() {
		Common::FileIOHelper::BeginDataPackLoad(stream, transform);
		Common::FileIOHelper::LoadVector3(stream, "World Rotation", worldRot);
		Common::FileIOHelper::LoadVector3(stream, "Local Position", localPos);
		Math::FTVector3 unused;
		Common::FileIOHelper::LoadVector3(stream, "Local Scale", unused);
		Common::FileIOHelper::LoadVector3(stream, "Local Rotation", unused);
		Common::FileIOHelper::LoadVector3(stream, "World Position", unused);
		Common::FileIOHelper::LoadVector3(stream, "World Scale", unused);
	};
	auto loadSiblings = [&]() {
		Common::FileIOHelper::LoadBasicString(stream, "Name", name);
		Common::FileIOHelper::LoadInt(stream, "ID", id);
		Common::FileIOHelper::LoadInt(stream, "Draw Order", drawOrder);
		Common::FileIOHelper::LoadBasicString(stream, "Actor Group", group);
		Common::FileIOHelper::LoadBool(stream, "State", active);
	};

	if (transformFirst)
	{
		loadTransform();
		loadSiblings();
	}
	else
	{
		loadSiblings();
		loadTransform();
	}

	Common::FTDS::String next("Next");
	Common::FileIOHelper::BeginDataPackLoad(stream, next);
}

static void TestActorSaveOrder()
{
	const std::string path = TempPath("foxtrot-keyed-actor.chunk");
	WriteChunk(
		path,
		"Actor Properties<8>\n"
		"\tChild List<2>\n"
		"\t\t1[int]\n"
		"\t\t22\n"
		"\t\t0[int]\n"
		"\t\t11\n"
		"\tParent[int]\n"
		"\t7\n"
		"\tState[bool]\n"
		"\ttrue\n"
		"\tActor Group[string]\n"
		"\tENEMY\n"
		"\tDraw Order[int]\n"
		"\t3\n"
		"\tTransform<6>\n"
		"\t\tLocal Position[Vector3]\n"
		"\t\t(1.000000,2.000000,3.000000)\n"
		"\t\tLocal Scale[Vector3]\n"
		"\t\t(4.000000,5.000000,6.000000)\n"
		"\t\tLocal Rotation[Vector3]\n"
		"\t\t(7.000000,8.000000,9.000000)\n"
		"\t\tWorld Position[Vector3]\n"
		"\t\t(10.000000,11.000000,12.000000)\n"
		"\t\tWorld Scale[Vector3]\n"
		"\t\t(13.000000,14.000000,15.000000)\n"
		"\t\tWorld Rotation[Vector3]\n"
		"\t\t(16.000000,17.000000,18.000000)\n"
		"\tID[int]\n"
		"\t42\n"
		"\tName[string]\n"
		"\tHero\n"
		"Next<0>\n");

	int child0 = 0;
	int child1 = 0;
	int parentId = 0;
	bool hasParent = false;
	bool active = false;
	Common::FTDS::String group;
	int drawOrder = 0;
	int id = 0;
	Common::FTDS::String name;
	Math::FTVector3 localPos;
	Math::FTVector3 worldRot;

	std::ifstream transformFirst;
	Open(path, transformFirst);
	LoadActorFields(transformFirst, true, child0, child1, parentId, hasParent, active, group, drawOrder, id, name, localPos, worldRot);

	Check(child0 == 11 && child1 == 22, "child ids follow saved keys, not file order");
	Check(hasParent && parentId == 7, "int parent id");
	Check(active, "actor active state");
	Check(group == "ENEMY", "actor group");
	Check(drawOrder == 3, "draw order");
	Check(id == 42, "actor id");
	Check(name == "Hero", "actor name");
	Check(SameVec(localPos, 1.0f, 2.0f, 3.0f), "local position after transform is loaded first");
	Check(SameVec(worldRot, 16.0f, 17.0f, 18.0f), "world rotation after transform is loaded first");

	child0 = child1 = parentId = drawOrder = id = 0;
	hasParent = active = false;
	group = Common::FTDS::String();
	name = Common::FTDS::String();
	std::ifstream fieldsFirst;
	Open(path, fieldsFirst);
	LoadActorFields(fieldsFirst, false, child0, child1, parentId, hasParent, active, group, drawOrder, id, name, localPos, worldRot);
	Check(child0 == 11 && child1 == 22 && parentId == 7 && id == 42, "actor fields survive transform loaded last");
	Check(name == "Hero" && group == "ENEMY" && active && drawOrder == 3, "sibling fields survive transform loaded last");

	const std::string nullParentPath = TempPath("foxtrot-keyed-actor-null-parent.chunk");
	WriteChunk(
		nullParentPath,
		"Actor Properties<8>\n"
		"\tChild List<0>\n"
		"\tParent[string]\n"
		"\tNULL OBJECT\n"
		"\tState[bool]\n"
		"\tfalse\n"
		"\tActor Group[string]\n"
		"\tDEFAULT\n"
		"\tDraw Order[int]\n"
		"\t1\n"
		"\tTransform<6>\n"
		"\t\tLocal Position[Vector3]\n"
		"\t\t(0,0,0)\n"
		"\t\tLocal Scale[Vector3]\n"
		"\t\t(1,1,1)\n"
		"\t\tLocal Rotation[Vector3]\n"
		"\t\t(0,0,0)\n"
		"\t\tWorld Position[Vector3]\n"
		"\t\t(0,0,0)\n"
		"\t\tWorld Scale[Vector3]\n"
		"\t\t(1,1,1)\n"
		"\t\tWorld Rotation[Vector3]\n"
		"\t\t(0,0,0)\n"
		"\tID[int]\n"
		"\t9\n"
		"\tName[string]\n"
		"\tOrphan\n"
		"Next<0>\n");

	std::ifstream orphan;
	Open(nullParentPath, orphan);
	Common::FTDS::String properties("Actor Properties");
	Common::FileIOHelper::BeginDataPackLoad(orphan, properties);
	Common::FTDS::String childPack("Child List");
	const size_t childCount = Common::FileIOHelper::BeginDataPackLoad(orphan, childPack).first;
	Check(childCount == 0, "empty child list");
	Common::FTDS::String parentType;
	Common::FileIOHelper::CopyUnconsumedFieldType(orphan, "Parent", parentType);
	Common::FTDS::String parentText;
	Common::FileIOHelper::LoadBasicString(orphan, "Parent", parentText);
	Check(parentType.Equal("string") && parentText.Equal("NULL OBJECT"), "missing parent stays NULL OBJECT");
	Common::FTDS::String transform("Transform");
	Common::FileIOHelper::BeginDataPackLoad(orphan, transform);
	Math::FTVector3 origin;
	Common::FileIOHelper::LoadVector3(orphan, "World Rotation", origin);
	Common::FileIOHelper::LoadVector3(orphan, "World Scale", origin);
	Common::FileIOHelper::LoadVector3(orphan, "World Position", origin);
	Common::FileIOHelper::LoadVector3(orphan, "Local Rotation", origin);
	Common::FileIOHelper::LoadVector3(orphan, "Local Scale", origin);
	Common::FileIOHelper::LoadVector3(orphan, "Local Position", origin);
	bool activeOrphan = true;
	Common::FTDS::String orphanGroup;
	int orphanDraw = 0;
	int orphanId = 0;
	Common::FTDS::String orphanName;
	Common::FileIOHelper::LoadBool(orphan, "State", activeOrphan);
	Common::FileIOHelper::LoadBasicString(orphan, "Actor Group", orphanGroup);
	Common::FileIOHelper::LoadInt(orphan, "Draw Order", orphanDraw);
	Common::FileIOHelper::LoadInt(orphan, "ID", orphanId);
	Common::FileIOHelper::LoadBasicString(orphan, "Name", orphanName);
	Common::FTDS::String next("Next");
	Common::FileIOHelper::BeginDataPackLoad(orphan, next);
	Check(!activeOrphan && orphanDraw == 1 && orphanId == 9, "null-parent actor scalars");
	Check(orphanName == "Orphan" && orphanGroup == "DEFAULT", "null-parent actor name and group");
}

static void ExpectAssert(const char* exe, const char* mode)
{
	std::string command = std::string("\"") + exe + "\" " + mode;
	const int code = std::system(command.c_str());
	Check(code != 0, mode);
}

static void TestReorderAndStreamPosition()
{
	const std::string path = TempPath("foxtrot-keyed-reorder.chunk");
	WriteChunk(
		path,
		"Camera Data<4>\n"
		"\tOffset[Vector3]\n"
		"\t(0.000000,1.000000,2.000000)\n"
		"\tPosition[Vector3]\n"
		"\t(3.000000,4.000000,5.000000)\n"
		"\tTarget Actor[string]\n"
		"\tNULL OBJECT\n"
		"\tZoom[float]\n"
		"\t2.500000\n"
		"Next<0>\n");

	std::ifstream stream;
	Open(path, stream);
	Common::FTDS::String packName("Camera Data");
	std::pair<size_t, Common::FTDS::String> opened =
		Common::FileIOHelper::BeginDataPackLoad(stream, packName);
	Check(opened.first == 4, "camera entry count");
	Check(opened.second == "Camera Data", "camera pack name");

	Common::FTDS::String nextHeader;
	Check(Common::FileIOHelper::GetLine(stream, nextHeader), "next header was consumed with the pack");
	Check(nextHeader == "Next<0>", "buffered pack leaves the stream on the following header");

	float zoom = 0.0f;
	Math::FTVector3 position;
	Common::FTDS::String target;
	Math::FTVector3 offset;
	Common::FTDS::String zoomKey("Zoom");
	Common::FTDS::String positionKey("Position");
	Common::FTDS::String targetKey("Target Actor");
	Common::FTDS::String offsetKey("Offset");
	Common::FileIOHelper::LoadFloat(stream, zoomKey, zoom);
	Common::FileIOHelper::LoadVector3(stream, positionKey, position);
	Common::FileIOHelper::LoadBasicString(stream, targetKey, target);
	Common::FileIOHelper::LoadVector3(stream, offsetKey, offset);

	Check(zoom == 2.5f, "zoom follows its key");
	Check(position.x == 3.0f && position.y == 4.0f && position.z == 5.0f, "position follows its key");
	Check(target == "NULL OBJECT", "target follows its key");
	Check(offset.x == 0.0f && offset.y == 1.0f && offset.z == 2.0f, "offset follows its key");
	Check(!Common::FileIOHelper::GetLine(stream, nextHeader), "camera pack popped after its fields were consumed");
}

static void TestDuplicateFields()
{
	const std::string path = TempPath("foxtrot-keyed-dll.chunk");
	WriteChunk(
		path,
		"DLL List<5>\n"
		"\tDLL[string]\n"
		"\tFoxtrotD3D11\n"
		"\tDLL[string]\n"
		"\tUI\n"
		"\tDLL[string]\n"
		"\tPhysics2D\n"
		"\tDLL[string]\n"
		"\tSound\n"
		"\tDLL[string]\n"
		"\tGame\n");

	std::ifstream stream;
	Open(path, stream);
	Common::FTDS::String packName("DLL List");
	Common::FileIOHelper::BeginDataPackLoad(stream, packName);
	const char* expected[] = { "FoxtrotD3D11", "UI", "Physics2D", "Sound", "Game" };
	Common::FTDS::String key("DLL");
	for (const char* name : expected)
	{
		Common::FTDS::String value;
		Common::FileIOHelper::LoadBasicString(stream, key, value);
		Check(value == name, "duplicate DLL keys stay in file order");
	}
}

static void TestDuplicatePacksAndChildNames()
{
	const std::string path = TempPath("foxtrot-keyed-packs.chunk");
	WriteChunk(
		path,
		"Components<3>\n"
		"\tBoxCollider2D<1>\n"
		"\t\tX[int]\n"
		"\t\t1\n"
		"\tSprite<0>\n"
		"\tBoxCollider2D<1>\n"
		"\t\tX[int]\n"
		"\t\t2\n");

	std::ifstream stream;
	Open(path, stream);
	Common::FTDS::String packName("Components");
	Common::FileIOHelper::BeginDataPackLoad(stream, packName);

	Common::FTDS::DynamicArray<Common::FTDS::String> names;
	Common::FileIOHelper::CopyChildDataPackNames(stream, names);
	Check(names.GetSize() == 3, "child pack name count");
	Check(names.At(0) == "BoxCollider2D" && names.At(1) == "Sprite" && names.At(2) == "BoxCollider2D",
		"child pack names keep file order and duplicates");

	Common::FTDS::String box("BoxCollider2D");
	Common::FTDS::String field("X");
	int first = 0;
	int second = 0;
	Common::FileIOHelper::BeginDataPackLoad(stream, box);
	Common::FileIOHelper::LoadInt(stream, field, first);
	Common::FileIOHelper::BeginDataPackLoad(stream, box);
	Common::FileIOHelper::LoadInt(stream, field, second);
	Check(first == 1 && second == 2, "duplicate pack names are consumed in file order");

	Common::FileIOHelper::CopyChildDataPackNames(stream, names);
	Check(names.GetSize() == 3, "copying child names does not consume packs");

	Common::FTDS::String sprite("Sprite");
	Common::FileIOHelper::BeginDataPackLoad(stream, sprite);
}

static void TestNestedBeforeSibling()
{
	const std::string path = TempPath("foxtrot-keyed-nested.chunk");
	WriteChunk(
		path,
		"Actor Properties<3>\n"
		"\tName[string]\n"
		"\tHero\n"
		"\tTransform<2>\n"
		"\t\tPosition[Vector3]\n"
		"\t\t(9.000000,8.000000,7.000000)\n"
		"\t\tRotation[float]\n"
		"\t\t1.500000\n"
		"\tActive[bool]\n"
		"\ttrue\n"
		"After<1>\n"
		"\tMarker[int]\n"
		"\t4\n");

	std::ifstream stream;
	Open(path, stream);
	Common::FTDS::String actor("Actor Properties");
	Common::FTDS::String transform("Transform");
	Common::FileIOHelper::BeginDataPackLoad(stream, actor);
	Common::FileIOHelper::BeginDataPackLoad(stream, transform);

	float rotation = 0.0f;
	Math::FTVector3 position;
	Common::FTDS::String rotationKey("Rotation");
	Common::FTDS::String positionKey("Position");
	Common::FileIOHelper::LoadFloat(stream, rotationKey, rotation);
	Common::FileIOHelper::LoadVector3(stream, positionKey, position);
	Check(rotation == 1.5f, "nested rotation");
	Check(position.x == 9.0f && position.y == 8.0f && position.z == 7.0f, "nested position");

	bool active = false;
	Common::FTDS::String activeKey("Active");
	Common::FTDS::String nameKey("Name");
	Common::FTDS::String name;
	Common::FileIOHelper::LoadBool(stream, activeKey, active);
	Common::FileIOHelper::LoadBasicString(stream, nameKey, name);
	Check(active, "sibling bool is read after the nested pack");
	Check(name == "Hero", "sibling string is read after the nested pack");

	Common::FTDS::String after("After");
	Common::FTDS::String markerKey("Marker");
	int marker = 0;
	Common::FileIOHelper::BeginDataPackLoad(stream, after);
	Common::FileIOHelper::LoadInt(stream, markerKey, marker);
	Check(marker == 4, "parent pops after its nested pack and sibling fields are consumed");
}

static void TestSeparateStreams()
{
	const std::string chunkPath = TempPath("foxtrot-keyed-chunk.chunk");
	const std::string listPath = TempPath("foxtrot-keyed-list.ftconfig");
	WriteChunk(chunkPath, "Components<1>\n\tCount[int]\n\t3\n");
	WriteChunk(listPath, "DLL List<1>\n\tDLL[string]\n\tSound\n");

	std::ifstream chunk;
	std::ifstream list;
	Open(chunkPath, chunk);
	Open(listPath, list);
	Common::FTDS::String components("Components");
	Common::FTDS::String dllList("DLL List");
	Common::FileIOHelper::BeginDataPackLoad(chunk, components);
	Common::FileIOHelper::BeginDataPackLoad(list, dllList);

	Common::FTDS::String dllKey("DLL");
	Common::FTDS::String dll;
	Common::FileIOHelper::LoadBasicString(list, dllKey, dll);
	int count = 0;
	Common::FTDS::String countKey("Count");
	Common::FileIOHelper::LoadInt(chunk, countKey, count);
	Check(dll == "Sound" && count == 3, "two streams keep separate packs");
}

static void TestLegacyStreamLoads()
{
	const std::string path = TempPath("foxtrot-keyed-legacy.chunk");
	WriteChunk(path, "Legacy<1>\n\tValue[int]\n\t7\nAfter<0>\n");

	std::ifstream byPointer;
	Open(path, byPointer);
	Common::FileIOHelper::BeginDataPackLoad(byPointer, "Legacy");
	int value = 0;
	Common::FTDS::String valueKey("Value");
	Common::FileIOHelper::LoadInt(byPointer, valueKey, value);
	Check(value == 7, "const char* BeginDataPackLoad buffers the pack for keyed reads");
	Common::FTDS::String header;
	Check(Common::FileIOHelper::GetLine(byPointer, header), "buffered legacy load leaves the following header");
	Check(header == "After<0>", "const char* BeginDataPackLoad does not consume the next root pack");

	std::ifstream byTemporary;
	Open(path, byTemporary);
	Common::FileIOHelper::BeginDataPackLoad(byTemporary, Common::FTDS::String("Legacy"));
	value = 0;
	Common::FileIOHelper::LoadInt(byTemporary, valueKey, value);
	Check(value == 7, "String temporaries buffer the pack for keyed reads");
}

static void TestEmptyPackPops()
{
	const std::string path = TempPath("foxtrot-keyed-empty.chunk");
	WriteChunk(path, "CSV<0>\nJSON<1>\n\tN[int]\n\t4\n");
	std::ifstream stream;
	Open(path, stream);
	Common::FTDS::String csv("CSV");
	Common::FTDS::String json("JSON");
	std::pair<size_t, Common::FTDS::String> opened = Common::FileIOHelper::BeginDataPackLoad(stream, csv);
	Check(opened.first == 0, "empty pack count");
	opened = Common::FileIOHelper::BeginDataPackLoad(stream, json);
	int number = 0;
	Common::FTDS::String key("N");
	Common::FileIOHelper::LoadInt(stream, key, number);
	Check(opened.second == "JSON" && number == 4, "empty pack pops before the next root pack");
}

static void TestRemainingScalars()
{
	const std::string path = TempPath("foxtrot-keyed-scalars.chunk");
	WriteChunk(
		path,
		"Values<5>\n"
		"\tU[unsigned int]\n"
		"\t12\n"
		"\tS[size]\n"
		"\t30\n"
		"\tB[bool]\n"
		"\tfalse\n"
		"\tV2[Vector2]\n"
		"\t(1.000000,2.000000)\n"
		"\tV4[Vector4]\n"
		"\t(1.000000,2.000000,3.000000,4.000000)\n");
	std::ifstream stream;
	Open(path, stream);
	Common::FTDS::String pack("Values");
	Common::FileIOHelper::BeginDataPackLoad(stream, pack);

	Math::FTVector4 vector4;
	Common::FTDS::String vector4Key("V4");
	Common::FileIOHelper::LoadVector4(stream, vector4Key, vector4);
	bool flag = true;
	Common::FTDS::String boolKey("B");
	Common::FileIOHelper::LoadBool(stream, boolKey, flag);
	size_t sizeValue = 0;
	Common::FTDS::String sizeKey("S");
	Common::FileIOHelper::LoadSize(stream, sizeKey, sizeValue);
	unsigned int unsignedValue = 0;
	Common::FTDS::String unsignedKey("U");
	Common::FileIOHelper::LoadUnsignedInt(stream, unsignedKey, unsignedValue);
	Math::FTVector2 vector2;
	Common::FTDS::String vector2Key("V2");
	Common::FileIOHelper::LoadVector2(stream, vector2Key, vector2);

	Check(unsignedValue == 12u, "unsigned int");
	Check(sizeValue == 30u, "size");
	Check(flag == false, "bool");
	Check(vector2.x == 1.0f && vector2.y == 2.0f, "vector2");
	Check(vector4.x == 1.0f && vector4.y == 2.0f, "vector4");
}

static void AssertMissingKey()
{
	const std::string path = TempPath("foxtrot-keyed-missing.chunk");
	WriteChunk(path, "Pack<1>\n\tA[int]\n\t1\n");
	std::ifstream stream;
	stream.open(path.c_str(), std::ios::binary);
	Common::FTDS::String pack("Pack");
	Common::FileIOHelper::BeginDataPackLoad(stream, pack);
	int value = 42;
	Common::FTDS::String missing("Missing");
	Common::FileIOHelper::LoadInt(stream, missing, value);
	Check(value == 42, "missing key leaves the output unchanged");
}

static void AssertTypeMismatch()
{
	const std::string path = TempPath("foxtrot-keyed-type.chunk");
	WriteChunk(path, "Pack<1>\n\tA[int]\n\t1\n");
	std::ifstream stream;
	stream.open(path.c_str(), std::ios::binary);
	Common::FTDS::String pack("Pack");
	Common::FileIOHelper::BeginDataPackLoad(stream, pack);
	float value = 42.0f;
	Common::FTDS::String key("A");
	Common::FileIOHelper::LoadFloat(stream, key, value);
	Check(value == 42.0f, "type mismatch leaves the output unchanged");
}

static void AssertParentNotSearched()
{
	const std::string path = TempPath("foxtrot-keyed-parent.chunk");
	WriteChunk(
		path,
		"Parent<2>\n"
		"\tA[int]\n"
		"\t5\n"
		"\tChild<1>\n"
		"\t\tB[int]\n"
		"\t\t6\n");
	std::ifstream stream;
	stream.open(path.c_str(), std::ios::binary);
	Common::FTDS::String parent("Parent");
	Common::FTDS::String child("Child");
	Common::FileIOHelper::BeginDataPackLoad(stream, parent);
	Common::FileIOHelper::BeginDataPackLoad(stream, child);
	int value = 42;
	Common::FTDS::String key("A");
	Common::FileIOHelper::LoadInt(stream, key, value);
}

static void AssertCopyWithoutPack()
{
	const std::string path = TempPath("foxtrot-keyed-closed.chunk");
	WriteChunk(path, "CSV<0>\n");
	std::ifstream stream;
	stream.open(path.c_str(), std::ios::binary);
	Common::FTDS::String csv("CSV");
	Common::FileIOHelper::BeginDataPackLoad(stream, csv);
	Common::FTDS::DynamicArray<Common::FTDS::String> names;
	Common::FileIOHelper::CopyChildDataPackNames(stream, names);
}

static void TestComponentList()
{
	const std::string path = TempPath("foxtrot-keyed-components.chunk");
	WriteChunk(
		path,
		"Components<2>\n"
		"\tBoxCollider2D<3>\n"
		"\t\tScale[Vector2]\n"
		"\t\t(2.000000,3.000000)\n"
		"\t\tOffset[Vector2]\n"
		"\t\t(4.000000,5.000000)\n"
		"\t\tDebug[bool]\n"
		"\t\ttrue\n"
		"\tBoxCollider2D<3>\n"
		"\t\tScale[Vector2]\n"
		"\t\t(8.000000,9.000000)\n"
		"\t\tOffset[Vector2]\n"
		"\t\t(1.000000,1.000000)\n"
		"\t\tDebug[bool]\n"
		"\t\tfalse\n"
		"Next<0>\n");

	std::ifstream stream;
	Open(path, stream);
	Common::FTDS::String components("Components");
	Common::FileIOHelper::BeginDataPackLoad(stream, components);
	Common::FTDS::DynamicArray<Common::FTDS::String> names;
	Common::FileIOHelper::CopyChildDataPackNames(stream, names);
	Check(names.GetSize() == 2, "two component packs");
	Check(names.At(0) == "BoxCollider2D" && names.At(1) == "BoxCollider2D", "duplicate component names stay in file order");

	Common::FileIOHelper::BeginDataPackLoad(stream, names.At(0));
	Math::FTVector2 firstScale;
	Math::FTVector2 firstOffset;
	bool firstDebug = false;
	Common::FileIOHelper::LoadVector2(stream, firstScale);
	Common::FileIOHelper::LoadVector2(stream, firstOffset);
	Common::FileIOHelper::LoadBool(stream, firstDebug);

	Common::FileIOHelper::BeginDataPackLoad(stream, names.At(1));
	Math::FTVector2 secondScale;
	Math::FTVector2 secondOffset;
	bool secondDebug = true;
	Common::FileIOHelper::LoadVector2(stream, secondScale);
	Common::FileIOHelper::LoadVector2(stream, secondOffset);
	Common::FileIOHelper::LoadBool(stream, secondDebug);

	Common::FTDS::String next("Next");
	Common::FileIOHelper::BeginDataPackLoad(stream, next);

	Check(firstScale.x == 2.0f && firstScale.y == 3.0f, "first collider scale");
	Check(firstOffset.x == 4.0f && firstOffset.y == 5.0f && firstDebug, "first collider offset and debug");
	Check(secondScale.x == 8.0f && secondScale.y == 9.0f, "second collider scale");
	Check(secondOffset.x == 1.0f && secondOffset.y == 1.0f && !secondDebug, "second collider is not the first");
}

static void TestActorPackNames()
{
	const std::string path = TempPath("foxtrot-keyed-actors.chunk");
	WriteChunk(
		path,
		"Actor Data<2>\n"
		"\tVillain<1>\n"
		"\t\tID[int]\n"
		"\t\t2\n"
		"\tHero<1>\n"
		"\t\tID[int]\n"
		"\t\t1\n"
		"Next<0>\n");

	std::ifstream stream;
	Open(path, stream);
	Common::FTDS::String actorData("Actor Data");
	Common::FileIOHelper::BeginDataPackLoad(stream, actorData);
	Common::FTDS::DynamicArray<Common::FTDS::String> names;
	Common::FileIOHelper::CopyChildDataPackNames(stream, names);
	Check(names.GetSize() == 2, "actor pack count");
	Check(names.At(0) == "Villain" && names.At(1) == "Hero", "actor packs keep file names");

	int heroId = 0;
	int villainId = 0;
	Common::FileIOHelper::BeginDataPackLoad(stream, names.At(1));
	Common::FileIOHelper::LoadInt(stream, "ID", heroId);
	Common::FileIOHelper::BeginDataPackLoad(stream, names.At(0));
	Common::FileIOHelper::LoadInt(stream, "ID", villainId);
	Common::FTDS::String next("Next");
	Common::FileIOHelper::BeginDataPackLoad(stream, next);
	Check(heroId == 1 && villainId == 2, "actor packs open by the name stored in the file");
}

static void TestResourceFields()
{
	const std::string path = TempPath("foxtrot-keyed-resources.chunk");
	WriteChunk(
		path,
		"CSV<2>\n"
		"\tCSV<2>\n"
		"\t\tPath[string]\n"
		"\t\tAssets/a.csv\n"
		"\t\tFileName[string]\n"
		"\t\ta.csv\n"
		"\tCSV<2>\n"
		"\t\tFileName[string]\n"
		"\t\tb.csv\n"
		"\t\tFileName[string]\n"
		"\t\tAssets/b.csv\n"
		"Next<0>\n");

	std::ifstream stream;
	Open(path, stream);
	Common::FTDS::String csv("CSV");
	Common::FileIOHelper::BeginDataPackLoad(stream, csv);
	Common::FTDS::DynamicArray<Common::FTDS::String> names;
	Common::FileIOHelper::CopyChildDataPackNames(stream, names);
	Check(names.GetSize() == 2 && names.At(0) == "CSV" && names.At(1) == "CSV", "resource child packs");

	bool isPack = true;
	Common::FTDS::String key;
	Common::FTDS::String typeName;
	Common::FileIOHelper::BeginDataPackLoad(stream, names.At(0));
	Check(Common::FileIOHelper::CopyUnconsumedEntry(stream, 0, isPack, key, typeName), "path entry is visible");
	Check(!isPack && key == "Path" && typeName == "string", "path stays unconsumed");
	Check(Common::FileIOHelper::CopyUnconsumedEntry(stream, 1, isPack, key, typeName), "file name entry is visible");
	Check(!isPack && key == "FileName", "file name follows path");

	Common::FTDS::String fileName;
	Common::FTDS::String relPath;
	Common::FileIOHelper::LoadBasicString(stream, "FileName", fileName);
	Common::FileIOHelper::LoadBasicString(stream, "Path", relPath);
	Check(fileName == "a.csv" && relPath == "Assets/a.csv", "path and file name follow their keys");

	Common::FileIOHelper::BeginDataPackLoad(stream, names.At(1));
	Common::FTDS::String firstName;
	Common::FTDS::String secondName;
	Common::FileIOHelper::LoadBasicString(stream, "FileName", firstName);
	Common::FileIOHelper::LoadBasicString(stream, "FileName", secondName);
	Check(firstName == "b.csv" && secondName == "Assets/b.csv", "repeated file name keys stay in file order");

	Common::FTDS::String next("Next");
	Common::FileIOHelper::BeginDataPackLoad(stream, next);
}

static void LoadBehavior(std::ifstream& stream, bool activeFirst, int& updateOrder, bool& active)
{
	Common::FTDS::String pack("Behavior");
	Common::FileIOHelper::BeginDataPackLoad(stream, pack);
	if (activeFirst)
	{
		Common::FileIOHelper::LoadBool(stream, "Is Active", active);
		Common::FileIOHelper::LoadInt(stream, "UpdateOrder", updateOrder);
		return;
	}

	Common::FileIOHelper::LoadInt(stream, "UpdateOrder", updateOrder);
	Common::FileIOHelper::LoadBool(stream, "Is Active", active);
}

// FTBehavior::SaveProperties writes Is Active, then UpdateOrder. The file stores that pair in reverse.
static void TestBehaviorSaveOrder()
{
	const std::string path = TempPath("foxtrot-keyed-behavior.chunk");
	{
		std::ofstream out(path.c_str(), std::ios::binary);
		Common::FileIOHelper::BeginDataPackSave(out, "Behavior");
		Common::FileIOHelper::SaveBool(out, "Is Active", false);
		Common::FileIOHelper::SaveInt(out, "UpdateOrder", 7);
		Common::FileIOHelper::EndDataPackSave(out, "Behavior");
		Common::FileIOHelper::SaveBufferToFile(out);
	}

	int updateOrder = 0;
	bool active = true;
	std::ifstream fileOrder;
	Open(path, fileOrder);
	LoadBehavior(fileOrder, false, updateOrder, active);
	Check(updateOrder == 7 && !active, "behavior fields in file order");

	updateOrder = 0;
	active = true;
	std::ifstream saveOrder;
	Open(path, saveOrder);
	LoadBehavior(saveOrder, true, updateOrder, active);
	Check(updateOrder == 7 && !active, "behavior fields reordered against save keys");
}

static void TestChunkDataSaveOrder()
{
	const std::string path = TempPath("foxtrot-keyed-chunk-data.chunk");
	{
		std::ofstream out(path.c_str(), std::ios::binary);
		Common::FileIOHelper::BeginDataPackSave(out, "Chunk Data");
		Common::FileIOHelper::SaveInt(out, "Actor Count", 42);
		Common::FileIOHelper::EndDataPackSave(out, "Chunk Data");
		Common::FileIOHelper::SaveBufferToFile(out);
	}

	std::ifstream stream;
	Open(path, stream);
	Common::FTDS::String pack("Chunk Data");
	Common::FileIOHelper::BeginDataPackLoad(stream, pack);
	int maxActor = 0;
	Common::FileIOHelper::LoadInt(stream, "Actor Count", maxActor);
	Check(maxActor == 42, "actor count follows its save key");
}

static void TestGameScriptSpeedField()
{
	const std::string path = TempPath("foxtrot-keyed-move-speed.chunk");
	WriteChunk(path, "Move<1>\n\tSpeed[float]\n\t120.000000\n");
	std::ifstream stream;
	Open(path, stream);
	Common::FTDS::String movePack("Move");
	Common::FileIOHelper::BeginDataPackLoad(stream, movePack);
	float speed = 0.0f;
	Common::FileIOHelper::LoadFloat(stream, "Speed", speed);
	Check(speed == 120.0f, "Move Speed loads from keyed float");
}

static void TestChunkListKeys()
{
	const std::string path = TempPath("foxtrot-keyed-chunk-list.chunk");
	WriteChunk(
		path,
		"Game Data<1>\n"
		"\tChunk List<2>\n"
		"\t\t1[string]\n"
		"\t\tCave\n"
		"\t\t0[string]\n"
		"\t\tTown\n");

	std::ifstream stream;
	Open(path, stream);
	Common::FileIOHelper::BeginDataPackLoad(stream, "Game Data");
	Common::FTDS::String chunkList("Chunk List");
	const size_t count = Common::FileIOHelper::BeginDataPackLoad(stream, chunkList).first;
	Check(count == 2, "chunk list count");

	Common::FTDS::String first;
	Common::FTDS::String second;
	Common::FileIOHelper::LoadBasicString(stream, "0", first);
	Common::FileIOHelper::LoadBasicString(stream, "1", second);
	Check(first == "Town" && second == "Cave", "chunk titles follow their keys, not file order");
}

int main(int argc, char** argv)
{
	_set_abort_behavior(0, _WRITE_ABORT_MSG | _CALL_REPORTFAULT);
	_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ASSERT, _CRTDBG_FILE_STDERR);
	_CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_FILE);
	_CrtSetReportFile(_CRT_ERROR, _CRTDBG_FILE_STDERR);

	if (argc > 1 && std::strcmp(argv[1], "missing") == 0)
	{
		AssertMissingKey();
		return gFailures != 0 ? 1 : 0;
	}
	if (argc > 1 && std::strcmp(argv[1], "type") == 0)
	{
		AssertTypeMismatch();
		return gFailures != 0 ? 1 : 0;
	}
	if (argc > 1 && std::strcmp(argv[1], "parent") == 0)
	{
		AssertParentNotSearched();
		return 0;
	}
	if (argc > 1 && std::strcmp(argv[1], "copy") == 0)
	{
		AssertCopyWithoutPack();
		return 0;
	}

	TestReorderAndStreamPosition();
	TestDuplicateFields();
	TestDuplicatePacksAndChildNames();
	TestNestedBeforeSibling();
	TestSeparateStreams();
	TestLegacyStreamLoads();
	TestEmptyPackPops();
	TestRemainingScalars();
	TestCameraSaveOrder();
	TestActorSaveOrder();
	TestComponentList();
	TestActorPackNames();
	TestResourceFields();
	TestBehaviorSaveOrder();
	TestChunkDataSaveOrder();
	TestGameScriptSpeedField();
	TestChunkListKeys();
	AssertMissingKey();
	AssertTypeMismatch();
	ExpectAssert(argv[0], "parent");
	ExpectAssert(argv[0], "copy");

	if (gFailures != 0)
	{
		std::fprintf(stderr, "%d failure(s)\n", gFailures);
		return 1;
	}
	std::puts("PASS keyed chunk load");
	return 0;
}

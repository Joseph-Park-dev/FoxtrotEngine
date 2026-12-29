/*
 * Project: Foxtrot Engine
 * Author: Unattributed
 * Last Updated: 2026-12-29T15:56:36.8293387+09:00
 */
// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "ComponentRegistry.h"

#include <fstream>
#include <utility>

#include <Windows.h>

#include "Debugging/DebugFuncs.h"
#include "FileSystem/DLLPath.h"
#include "FileSystem/GraphicsPluginId.h"
#include "FileSystem/FileIOHelper.h"
#include "FileSystem/NullKeys.h"

namespace
{
	constexpr const char* DLL_LIST = ".\\DLL List.ftconfig";
	// The Add Components menu merges engine plugins and up to 64 Game scripts.
	constexpr size_t COMPONENT_FACTORY_CAPACITY = 128;
}

namespace Editor
{
	/// @brief Returns the component factories collected from imported DLLs.
	/// @return Borrowed map keyed by component name.
	Common::FTDS::HashMap<Common::FTDS::String, ComponentFactoryEntry>& ComponentRegistry::GetComponentFactories()
	{
		return mComponentFactories;
	}

	/// @brief Resolves one imported module and merges its component factories into the registry.
	/// @param name Module name without the .dll extension.
	void ComponentRegistry::QueryImportedModule(const Common::FTDS::String& name)
	{
		if (name.IsEmpty())
			return;

		Common::FTDS::String fileName(name);
		fileName.Append(".dll");

		HMODULE module = GetModuleHandleA(fileName.C_Str());
		if (!module && Common::IsGraphicsPluginModuleName(name))
			module = GetModuleHandleA(Common::DLLPath::DX11);
		if (!module)
			return;

		using SetComponentFactoryFn = void(__cdecl*)(Common::FTDS::HashMap<Common::FTDS::String, ComponentFactoryEntry>&);
		auto setFactory				= reinterpret_cast<SetComponentFactoryFn>(GetProcAddress(module, "SetComponentFactory"));
		if (!setFactory)
			return;

		setFactory(mComponentFactories);
	}

	/// @brief Loads component factories from the DLLs named in DLL List.ftconfig.
	void ComponentRegistry::FetchFromImportedDLLs()
	{
		mComponentFactories.Clear();
		bool queriedGame = false;
		auto query		 = [&](const Common::FTDS::String& name) {
			if (name.Equal("Game") || name.Equal("Game.dll"))
				queriedGame = true;
			QueryImportedModule(name);
		};

		std::ifstream dllList = std::ifstream(DLL_LIST);
		if (!dllList.is_open())
			Common::Debug::LogError(__LINE__, __FILE__, "Failed to read DLL List.ftconfig");
		else
		{
			try
			{
				const std::streampos pos = dllList.tellg();
				Common::FTDS::String header;
				const bool read = Common::FileIOHelper::GetLine(dllList, header);
				dllList.clear();
				dllList.seekg(pos);
				// A file whose first line is not a pack header is rewound here, outside FileIOHelper.
				const bool packHeader = read && header.RFind("<") != -1;
				if (!packHeader)
				{
					dllList.clear();
					dllList.seekg(0, std::ios::beg);

					Common::FTDS::String line;
					while (Common::FileIOHelper::GetLine(dllList, line))
					{
						query(line);
						line.Clear();
					}
				}
				else
				{
					Common::FTDS::String pack("DLL List");
					std::pair<size_t, Common::FTDS::String> opened = Common::FileIOHelper::BeginDataPackLoad(dllList, pack);
					Common::FTDS::String dll;
					Common::FTDS::String key("DLL");
					for (size_t i = 0; i < opened.first; ++i)
					{
						Common::FileIOHelper::LoadBasicString(dllList, key, dll);
						query(dll);
						dll.Clear();
					}
				}
				Common::FileIOHelper::EndBufferedLoad(dllList);
			}
			catch (...)
			{
				mComponentFactories.Clear();
				queriedGame = false;
				Common::Debug::LogError(__LINE__, __FILE__, "Failed to read DLL List.ftconfig");
			}
		}

		// Game behaviors live in Game.dll even when the DLL list omits that entry.
		if (!queriedGame)
		{
			Common::FTDS::String game("Game");
			QueryImportedModule(game);
		}
	}

	/// @brief Initializes the component factory map.
	ComponentRegistry::ComponentRegistry()
		: mComponentFactories(COMPONENT_FACTORY_CAPACITY)
	{
	}

	/// @brief Releases record nodes owned by the factory map.
	ComponentRegistry::~ComponentRegistry()
	{
		mComponentFactories.Clear();
	}
} // namespace Editor

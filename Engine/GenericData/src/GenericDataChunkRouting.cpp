// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "pch.h"
#include "GenericData/GenericDataChunkRouting.h"

#include "GenericData/ResourceManager.h"

#ifndef WIN32_LEAN_AND_MEAN
	#define WIN32_LEAN_AND_MEAN
#endif
#include <Windows.h>

namespace GenericData
{
#ifdef FOXTROT_EDITOR
	void SaveReferencedResources(std::ofstream& ofs)
	{
		ResourceManager::GetInstance()->GetCSVs()->SaveReferencedResourcesToChunk(ofs);
		ResourceManager::GetInstance()->GetJSONs()->SaveReferencedResourcesToChunk(ofs);
		ResourceManager::GetInstance()->GetTexts()->SaveReferencedResourcesToChunk(ofs);
	}

	void LoadReferencedResources(std::ifstream& ifs, HINSTANCE__* module)
	{
		ResourceManager::GetInstance()->GetTexts()->LoadReferencedResourcesFromChunk(ifs, module, nullptr);
		ResourceManager::GetInstance()->GetJSONs()->LoadReferencedResourcesFromChunk(ifs, module, nullptr);
		ResourceManager::GetInstance()->GetCSVs()->LoadReferencedResourcesFromChunk(ifs, module, nullptr);
	}

#else
	void SaveReferencedResources(std::ofstream&) {}
	void LoadReferencedResources(std::ifstream&, HINSTANCE__*) {}
#endif
} // namespace GenericData

extern "C" void __cdecl LoadReferencedResourcesFromCorePack(std::ifstream& ifs)
{
#ifdef FOXTROT_EDITOR
	HMODULE module = GetModuleHandleA("GenericData.dll");
	GenericData::LoadReferencedResources(ifs, module);
#else
	(void)ifs;
#endif
}
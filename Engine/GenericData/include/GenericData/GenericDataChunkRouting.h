// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
#pragma once

#include "Plugin/GenericDataExports.h"
#include <iosfwd>

struct HINSTANCE__;

namespace GenericData
{
	/// @brief Writes referenced CSV, JSON, and text packs into an open chunk stream.
	void SaveReferencedResources(std::ofstream& ofs);
	/// @brief Loads CSV, JSON, and text resource packs from a chunk substream.
	/// @param module Module that exports SetResourceFactory for generic-data types.
	void LoadReferencedResources(std::ifstream& ifs, HINSTANCE__* module);
} // namespace GenericData

/// @brief Loads generic-data packs still embedded in a legacy Core resource section.
extern "C" GENERICDATA_API void __cdecl LoadReferencedResourcesFromCorePack(std::ifstream& ifs);
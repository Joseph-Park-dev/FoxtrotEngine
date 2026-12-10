// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#ifdef FOXTROT_EDITOR

	#include "FTCSV.h"
	#include "FTJSON.h"
	#include "FTText.h"
	#include "GenericData/ResourceAccess.h"
	#include "Plugin/EditorExports.h"

	#define IMGUI_DEFINE_MATH_OPERATORS
	#include <imgui/imgui.h>

	extern "C" EDITOR_API void Editor_DrawGenericDataResources()
	{
		if (!ImGui::GetCurrentContext())
			return;

		if (Common::ResourcePack<GenericData::FTCSV>* csvs = GetCSVs())
			csvs->DisplayLoadedResources("CSVs");
		if (Common::ResourcePack<GenericData::FTJSON>* jsons = GetJSONs())
			jsons->DisplayLoadedResources("JSONs");
		if (Common::ResourcePack<GenericData::FTText>* texts = GetTexts())
			texts->DisplayLoadedResources("Texts");
	}

#endif // FOXTROT_EDITOR
// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
#pragma once

#include "Plugin/GenericDataExports.h"
#include "ResourceSystem/ResourcePack.h"

namespace GenericData
{
	class FTCSV;
	class FTJSON;
	class FTText;
} // namespace GenericData

extern "C"
{
	/// @brief Returns a loaded CSV resource by key.
	GENERICDATA_API GenericData::FTCSV* GetCSV(const char* key);
	/// @brief Returns a loaded JSON resource by key.
	GENERICDATA_API GenericData::FTJSON* GetJSON(const char* key);
	/// @brief Returns a loaded text resource by key.
	GENERICDATA_API GenericData::FTText* GetText(const char* key);

	GENERICDATA_API Common::ResourcePack<GenericData::FTJSON>* GetJSONs();
	GENERICDATA_API Common::ResourcePack<GenericData::FTText>* GetTexts();
	GENERICDATA_API Common::ResourcePack<GenericData::FTCSV>* GetCSVs();
}
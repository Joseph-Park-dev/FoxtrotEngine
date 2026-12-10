// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
#pragma once

#include "FTCSV.h"
#include "FTJSON.h"
#include "FTText.h"
#include "ResourceSystem/ResourcePack.h"
#include "Utility/SingletonMacro.h"

namespace GenericData
{
	class ResourceManager
	{
		SINGLETON(ResourceManager)

	public:
		FTCSV* GetCSV(const char* key);
		FTJSON* GetJSON(const char* key);
		FTText* GetText(const char* key);

		Common::ResourcePack<FTCSV>* GetCSVs();
		Common::ResourcePack<FTJSON>* GetJSONs();
		Common::ResourcePack<FTText>* GetTexts();

	private:
		Common::ResourcePack<FTCSV>* mCSVs;
		Common::ResourcePack<FTJSON>* mJSONs;
		Common::ResourcePack<FTText>* mTexts;

#ifdef FOXTROT_EDITOR
	public:
		void LoadAllResourcesInAsset(Common::FTDS::String* dir);
#endif
	};
} // namespace GenericData
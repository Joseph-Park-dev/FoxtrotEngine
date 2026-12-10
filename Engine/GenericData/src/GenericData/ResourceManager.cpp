// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "pch.h"
#include "GenericData/ResourceManager.h"

#include "FTJSON.h"
#include "FTText.h"
#include "FileSystem/FileTypes.h"

namespace GenericData
{
	using namespace Common;

	ResourceManager::ResourceManager()
		: mCSVs(DBG_NEW ResourcePack<FTCSV>(0))
		, mJSONs(DBG_NEW ResourcePack<FTJSON>(0))
		, mTexts(DBG_NEW ResourcePack<FTText>(0))
	{
	}

	ResourceManager::~ResourceManager()
	{
		delete mCSVs;
		delete mJSONs;
		delete mTexts;
	}

	FTCSV* ResourceManager::GetCSV(const char* key)
	{
		return mCSVs->GetResource(key);
	}

	FTJSON* ResourceManager::GetJSON(const char* key)
	{
		return mJSONs->GetResource(key);
	}

	FTText* ResourceManager::GetText(const char* key)
	{
		return mTexts->GetResource(key);
	}

	ResourcePack<FTCSV>* ResourceManager::GetCSVs()
	{
		return mCSVs;
	}

	ResourcePack<FTJSON>* ResourceManager::GetJSONs()
	{
		return mJSONs;
	}

	ResourcePack<FTText>* ResourceManager::GetTexts()
	{
		return mTexts;
	}

#ifdef FOXTROT_EDITOR
	void ResourceManager::LoadAllResourcesInAsset(FTDS::String* dir)
	{
		const char* assetDir = dir->C_Str();
		mCSVs->LoadAllResourcesInAsset(assetDir, FileTypes::CSV);
		mJSONs->LoadAllResourcesInAsset(assetDir, FileTypes::JSON);
		mTexts->LoadAllResourcesInAsset(assetDir, FileTypes::TEXT);
	}

#endif
} // namespace GenericData
// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "ResourceSystem/FTResource.h"

namespace Common
{
	void FTResource::SaveProperties(std::ofstream& ofs)
	{
		if (mMetaData)
			mMetaData->SaveProperties(ofs);
	}

	void FTResource::LoadProperties(std::ifstream& ifs)
	{
		if (mMetaData)
			mMetaData->LoadProperties(ifs);
	}

	Common::FTDS::String* FTResource::GetFileName()
	{
		return mMetaData ? mMetaData->FileName : nullptr;
	}

	Common::FTDS::String* FTResource::GetRelativePath()
	{
		return mMetaData ? mMetaData->Path : nullptr;
	}

	void FTResource::SetFileName(Common::FTDS::String& val)
	{
		if (mMetaData && mMetaData->FileName)
			mMetaData->FileName->Assign(val);
	}

	void FTResource::SetRelativePath(Common::FTDS::String& val)
	{
		if (mMetaData && mMetaData->Path)
			mMetaData->Path->Assign(val);
	}

#ifdef FOXTROT_EDITOR
	bool FTResource::IsReferenced() const
	{
		return mMetaData && 0 < mMetaData->RefCount;
	}

	void FTResource::AddRefCount()
	{
		if (mMetaData)
			++mMetaData->RefCount;
	}

	void FTResource::SubtractRefCount()
	{
		if (mMetaData)
			--mMetaData->RefCount;
	}
#endif

	FTResource::FTResource()
		: mMetaData(DBG_NEW ResourceData())
	{
		mMetaData->FileName = DBG_NEW Common::FTDS::String;
		mMetaData->Path		= DBG_NEW Common::FTDS::String;
#ifdef FOXTROT_EDITOR
		mMetaData->RefCount = 0;
#endif
	}

	FTResource::FTResource(FTResourceDef& resDef)
		: mMetaData(DBG_NEW ResourceData())
	{
		mMetaData->FileName = DBG_NEW Common::FTDS::String(resDef.FileName);
		mMetaData->Path		= DBG_NEW Common::FTDS::String(resDef.Path);
#ifdef FOXTROT_EDITOR
		mMetaData->RefCount = resDef.RefCount;
#endif
	}

	FTResource::~FTResource()
	{
		if (mMetaData)
		{
			delete mMetaData->FileName;
			delete mMetaData->Path;
			delete mMetaData;
		}
	}
} // namespace Common
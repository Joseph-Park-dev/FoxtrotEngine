// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "pch.h"
#include "Plugin/ModuleAdapter.h"
#include "Debugging/DebugMemAlloc.h"

extern "C" Common::IPlugin* CreatePlugin(const char*);

static Common::IPlugin* Create()
{
	return CreatePlugin("GenericData");
}

FT_EXPORT Foxtrot::Status FT_CALL FtGetModuleAPI(uint32_t abi, uint32_t bytes, Foxtrot::ModuleAPI* out) noexcept
{
	return Foxtrot::MakePluginAPI(abi, bytes, out, "GenericData", Create);
}
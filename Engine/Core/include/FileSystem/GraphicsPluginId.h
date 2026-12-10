#pragma once

#include "FileSystem/DLLPath.h"
#include "FTDS/Static/FTString.h"

namespace Common
{
	/// @brief Registry/chunk plugin key for the DX11 renderer module (accepts legacy FoxtrotD3D11 keys).
	inline bool IsGraphicsPluginRegistryKey(const Common::FTDS::String& key)
	{
		return key.Equal("FoxtrotDX11") || key.Equal("FoxtrotD3D11");
	}

	/// @brief DLL List or component-factory module name for the graphics plugin.
	inline bool IsGraphicsPluginModuleName(const Common::FTDS::String& name)
	{
		return name.Equal("DX11") || name.Equal("D3D11") || IsGraphicsPluginRegistryKey(name);
	}
} // namespace Common
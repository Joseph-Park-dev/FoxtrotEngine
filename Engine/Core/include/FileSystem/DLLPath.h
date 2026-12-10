#pragma once

#include <cstring>

namespace Common
{
	namespace DLLPath
	{
		constexpr const char* CORE		 = "Core.dll";
		constexpr const char* GENERIC_DATA = "GenericData.dll";
		constexpr const char* DX11		 = "FoxtrotDX11.dll";

#ifdef FOXTROT_EDITOR
		constexpr const char* CORE_EDITOR  = "Core.dll";
		constexpr const char* DX11_EDITOR = "FoxtrotDX11.dll";
		constexpr const char* EDITOR	   = "Editor.dll";
#endif // FOXTROT_EDITOR

		/// @brief True for graphics plugin ids stored in DLL List, chunks, or module host (includes legacy D3D11 names).
		inline bool IsGraphicsPluginId(const char* name) noexcept
		{
			if (!name)
				return false;
			return std::strcmp(name, "DX11") == 0 || std::strcmp(name, "D3D11") == 0
				|| std::strcmp(name, "FoxtrotDX11") == 0 || std::strcmp(name, "FoxtrotD3D11") == 0;
		}
	} // namespace DLLPath
} // namespace Common
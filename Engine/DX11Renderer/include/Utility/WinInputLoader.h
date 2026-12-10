#pragma once
#include <Windows.h>
#include "Factory/IInputSysFactory.h"

namespace DX11
{
	inline HMODULE& LazyWinInputModuleRef() noexcept
	{
		static HMODULE lazy = nullptr;
		return lazy;
	}

	inline HMODULE ResolveWinInputModule()
	{
		HMODULE module = GetModuleHandleW(L"WinInputSystem.dll");
		if (module)
			return module;
		module = LoadLibraryW(L"WinInputSystem.dll");
		if (module)
			LazyWinInputModuleRef() = module;
		return module;
	}

	inline void ReleaseLazyWinInputModule() noexcept
	{
		HMODULE& lazy = LazyWinInputModuleRef();
		if (lazy)
		{
			FreeLibrary(lazy);
			lazy = nullptr;
		}
	}

	inline Core::IInputSysFactory* GetWinInputSysFactory()
	{
		using FactoryFn = Core::IInputSysFactory* (*)();
		static FactoryFn getFactory = nullptr;
		if (!getFactory)
		{
			HMODULE module = ResolveWinInputModule();
			if (module)
				getFactory = reinterpret_cast<FactoryFn>(GetProcAddress(module, "GetInputSysFactory"));
		}
		return getFactory ? getFactory() : nullptr;
	}
} // namespace DX11
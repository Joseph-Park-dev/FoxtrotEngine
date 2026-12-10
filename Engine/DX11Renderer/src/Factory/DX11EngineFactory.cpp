// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Factory/DX11EngineFactory.h"

#include "Debugging/DebugMemAlloc.h"
#include "Renderer/DX11Window.h"
#include "Renderer/DX11Renderer.h"
#include "Utility/WinInputLoader.h"
#include "Renderer/Camera.h"
// #include "Manager/ResourceManager.h"  // DX11::ResourceManager

#include <d3d11.h>

namespace DX11
{
	Core::IWindow* DX11EngineFactory::CreateWindow(
		const char*        title,
		unsigned int       width,
		unsigned int       height,
		DX11::FTRectArea*  renderArea)
	{
		return DBG_NEW DX11Window(title, width, height, renderArea);
	}

	Core::IRenderer* DX11EngineFactory::CreateRenderer(Core::IWindow* window)
	{
		// Safe downcast - factory guarantees window type matches renderer type
		DX11Window* d3dWindow = static_cast<DX11Window*>(window);
		return DBG_NEW DX11Renderer(d3dWindow);
	}

	Core::IInputDevice* DX11EngineFactory::CreateInputDevice()
	{
		Core::IInputSysFactory* input = GetWinInputSysFactory();
		return input ? input->CreateInputDevice() : nullptr;
	}

	Core::ICamera* DX11EngineFactory::CreateCamera()
	{
		// Camera is a singleton in current design; return the instance
		// Alternatively, create a new camera instance if design changes
		return Camera::GetInstance();
	}

	Core::IResourceManager* DX11EngineFactory::CreateResourceManager()
	{
		// TODO: Return DX11::ResourceManager when it implements IResourceManager
		// return DX11::ResourceManager::GetInstance();
		return nullptr;
	}

	bool DX11EngineFactory::IsBackendAvailable() const
	{
		// Check if D3D11 is available on this system
		ID3D11Device* testDevice = nullptr;
		D3D_FEATURE_LEVEL featureLevel;

		HRESULT hr = D3D11CreateDevice(
			nullptr,                   // Default adapter
			D3D_DRIVER_TYPE_HARDWARE,  // Hardware device
			nullptr,                   // No software rasterizer
			0,                         // No flags
			nullptr,                   // Default feature levels
			0,                         // Feature level count
			D3D11_SDK_VERSION,
			&testDevice,
			&featureLevel,
			nullptr);

		if (SUCCEEDED(hr) && testDevice)
		{
			testDevice->Release();
			return true;
		}
		return false;
	}
} // namespace DX11

//////////////////////////////////////////
////// DLL Export ////////////////////////
//////////////////////////////////////////

extern "C" __declspec(dllexport) Core::IEngineFactory* CreateEngineFactory()
{
	return DBG_NEW DX11::DX11EngineFactory();
}

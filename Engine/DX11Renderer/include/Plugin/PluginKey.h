#pragma once
#include "Renderer/DX11Window.h"

namespace DX11
{
	class FTRectArea;
} // namespace DX11

namespace DX11
{
	class DX11Window;
	class DX11Renderer;
	class DX11InputDevice;
	class ViewportRenderer;

	using CREATE_WINDOW		 = DX11::DX11Window* (*)(const char*, unsigned int, unsigned int, DX11::FTRectArea*);
	using CREATE_WINDOW_PROC = DX11::DX11Window* (*)(const char*, unsigned int, unsigned int, DX11::FTRectArea*, WNDPROC, WNDPROC_Params*);
	using CREATE_RENDERER	 = DX11::DX11Renderer* (*)(DX11::DX11Window*);
	using CREATE_INPUTDEVICE = DX11::DX11InputDevice* (*)();
	using CREATE_VP_RENDERER = DX11::ViewportRenderer* (*)();

	namespace PluginKey
	{
		constexpr const char* DX11				  = "DX11";
		constexpr const char* CREATE_DX11_WINDOW = "CreateDX11Window";
		constexpr const char* CREATE_RENDERER	  = "CreateRenderer";
		constexpr const char* CREATE_INPUTDEVICE  = "CreateInputDevice";
		constexpr const char* CREATE_FTRECTAREA	  = "CreateFTRectArea";
		constexpr const char* CREATE_VP_RENDERER  = "CreateViewportRenderer";
		constexpr const char* SAVE_PROPERTIES	  = "SaveProperties";
		constexpr const char* LOAD_PROPERTIES	  = "LoadProperties";
	} // namespace PluginKey
} // namespace DX11
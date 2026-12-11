// ----------------------------------------------------------------
// Foxtrot Engine 2D — shared Dear ImGui DLL import/export
// Copyright (C) 2025 JungBae Park. All rights reserved.
// ----------------------------------------------------------------

#pragma once

#ifdef FOXTROT_IMGUI_BACKEND_BUILD
	#define IMGUI_API
	#define IMGUI_IMPL_API
	#define IGFD_API __declspec(dllimport)
#elif defined(FOXTROT_IMGUI_BUILD)
	#define IMGUI_API __declspec(dllexport)
	#define IGFD_API __declspec(dllexport)
#else
	#define IMGUI_API __declspec(dllimport)
	#define IGFD_API __declspec(dllimport)
#endif
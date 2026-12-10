// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Base class for all Components (foundation include root).
/// </summary>

#pragma once
#include <iosfwd>

namespace Renderer
{
	class IRenderer;
	class ICamera;
} // namespace Renderer

namespace InputSystem
{
	class IInputDevice;
} // namespace InputSystem

namespace Common
{
	class IActor;

	class IComponent
	{
	public:
		virtual ~IComponent() = default;

	public:
		virtual void Initialize() = 0;
		virtual void Setup()		= 0;

	public:
		virtual void ProcessInput(InputSystem::IInputDevice* inputDevice)					   = 0;
		virtual void Update(float deltaTime)												   = 0;
		virtual void LateUpdate(float deltaTime)											   = 0;
		virtual void Render(Renderer::IRenderer* renderer, Renderer::ICamera* camInst) = 0;

	public:
		virtual void SaveProperties(std::ofstream& ofs) = 0;
		virtual void LoadProperties(std::ifstream& ifs) = 0;

	public:
		virtual const char*	GetName()		 = 0;
		virtual IActor*		GetOwner()		 = 0;
		virtual void		CloneTo(IActor* actor) = 0;

#ifdef FOXTROT_EDITOR
	public:
		virtual void EditorUpdate(float deltaTime)											 = 0;
		virtual void EditorRender(Renderer::IRenderer* renderer, Renderer::ICamera* camInst) = 0;
		virtual void EditorUIUpdate()														 = 0;
#endif // FOXTROT_EDITOR
	};

	namespace ChunkKey
	{
		constexpr const char* COMPONENTS = "Components";
	}
} // namespace Common
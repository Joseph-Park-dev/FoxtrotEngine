// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// A singleton that manages debug shapes for components
/// e.g. Collider2DComponent
/// </summary>

#pragma once
#include "Plugin/DX11Exports.h"
#include "Entity/Entity.h"

#include <string>
#include <d3d11.h>
#include <wrl.h>

#include "FTDS/Dynamic/DynamicArray.h"
#include "FTMath.h"

namespace Renderer
{
	class ICamera;
}

namespace DX11
{
	class FTRectangle;
	class FTShape;
	struct DebugShapesLineState;
	class DX11Renderer;
	class DX11PSO;

	// This provides a context to render shapes as DebugShapes
	class DebugShapes
	{
	public:
		/// @brief Returns the shared instance used by this manager.
		DX11_API static DebugShapes* GetInstance();
		/// @brief Deletes the shared instance and clears the singleton pointer.
		DX11_API static void Destroy();

		DebugShapes(const DebugShapes&) = delete;

	public:
		DX11_API FTRectangle* AddRectangle();

		/// @brief Queues a world-space debug line for the current frame.
		/// @param startPos Line start in world space.
		/// @param endPos Line end in world space.
		/// @param color RGB color (0–1).
		DX11_API void DrawLine(const Math::FTVector3& startPos, const Math::FTVector3& endPos, const Math::FTVector3& color);
		// Adds the created shape to the std::vector.
		/// @brief Registers a shape for subsequent rendering.
		/// @param shape Shape to register, remove, or render.
		DX11_API void AddShape(FTShape* shape);

		// To delete an individual shape, this member function can be called.
		// Do not delete debug shapes manually in Components.
		/// @brief Removes a shape from the managed rendering collection.
		/// @param shape Shape to register, remove, or render.
		DX11_API void RemoveShape(FTShape* shape);

		// The debug shapes is batch-deleted automatically in this member function.
		// Do not delete debug shapes manually in Components.
		/// @brief Deletes the scene's managed actors and clears its collections.
		DX11_API void DeleteAll();

	public:
		/// @brief Initializes the services and state required before this object's runtime lifecycle begins.
		/// @param renderer Renderer providing the graphics device and current render state.
		DX11_API void Initialize(DX11Renderer* renderer);

		/// @brief Re-resolves debug PSOs after default GPU resources are loaded (safe to call once after LoadDefaultResources).
		DX11_API void ResolvePSOsAfterResourcesLoaded();

		// Batch renders shapes.
		// It is not necessary to render shapes manually from the Components
		/// @brief Clears queued world-space lines after all render passes for the frame.
		DX11_API void ClearFrameLines();

		/// @brief Submits this object's graphics work for the current frame.
		/// @param renderer Renderer providing the graphics device and current render state.
		/// @param camera View/projection for this pass (world-space queued lines). Falls back to game camera when null.
		DX11_API void Render(DX11::DX11Renderer* renderer, Renderer::ICamera* camera = nullptr);

		void			   RenderQueuedLines(DX11Renderer* renderer, Renderer::ICamera* camera);
		Renderer::ICamera* ResolveGameCamera();

	private:
		Common::FTDS::DynamicArray<FTShape*>* mShapes;
		DebugShapesLineState*				  mLineState;

	private:
		DX11Renderer*	   mRenderer;
		Renderer::ICamera* mCamera;
		DX11PSO*		   mShapePSO;
		DX11PSO*		   mLinePSO;
		bool			   mLineBatchInitialized;
		bool			   mShapePsoLookupAttempted;
		bool			   mLinePsoLookupAttempted;

		void BindRenderer(DX11Renderer* renderer);
		void TryResolvePSOs();

		static constexpr const char* DEBUG_SHAPE_PSO = "DebugShapePSO";
		static constexpr const char* DEBUG_LINE_PSO	 = "DebugLinePSO";

	protected:
		DX11_API DebugShapes();
		DX11_API ~DebugShapes();

	private:
		static DebugShapes* mInstance;
	};
} // namespace DX11

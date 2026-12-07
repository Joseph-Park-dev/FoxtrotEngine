// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Debug line geometry drawn as a line list (world-space endpoints).
/// </summary>

#pragma once
#include "ResourceSystem/Shape/FTShape.h"

#include <Plugin/D3D11Exports.h>

namespace Graphics
{
	class ICamera;
}

namespace D3D11
{
	class D3D11Renderer;

	class FTLine : public FTShape
	{
	public:
		/// @brief Initializes GPU resources for batched debug lines.
		/// @param renderer Renderer providing the graphics device and current render state.
		D3D11_API void Initialize(D3D11Renderer* renderer) override;

	public:
		/// @brief Uploads line vertices for the current frame.
		/// @param renderer Renderer providing the graphics device and current render state.
		/// @param vertices World-space debug vertices (pairs per segment).
		/// @param vertexCount Number of vertices; must be even and at least 2 to draw.
		D3D11_API void UploadVertices(D3D11Renderer* renderer, const DebugVertex* vertices, UINT vertexCount);

		/// @brief Updates constant buffers from the active camera.
		/// @param cameraInst Camera supplying the view and projection for this draw.
		D3D11_API void PrepareForRender(Graphics::ICamera* cameraInst);

		/// @brief Draws uploaded line vertices with the active debug line pipeline.
		/// @param renderer Renderer providing the graphics device and current render state.
		D3D11_API void RenderLine(D3D11Renderer* renderer);

	public:
		/// @brief Initializes line batch state.
		FTLine();
		~FTLine() override;

	private:
		UINT mUploadedVertexCapacity;
	};
} // namespace D3D11
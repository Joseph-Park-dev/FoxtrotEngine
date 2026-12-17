// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Displays viewport as a RenderTexture, showing the Scene.
/// </summary>

#pragma once
#include "Plugin/DX11Exports.h"
#include "Plugin/DX11Exports.h"
#include <wrl/client.h>
#include <d3d11.h>


namespace DX11
{
	class FTRectArea;
} // namespace DX11

namespace DX11
{
	class DX11Renderer;
	class ViewportRenderer
	{
	public:
		/// @brief Creates the viewport or resource texture and associated views.
		/// @param renderer Renderer providing the graphics device and current render state.
		/// @param xSize Horizontal extent.
		/// @param ySize Vertical extent.
		DX11_API void InitializeTexture(DX11::DX11Renderer* renderer, float xSize, float ySize);

		/// @brief Binds and clears the render target and configures the viewport for a rendering pass.
		/// @param renderer Renderer providing the graphics device and current render state.
		DX11_API void BeginRender(DX11::DX11Renderer* renderer);
		// Switches the RenderTarget to this object's, renders the scene,
		// and switch RenderTarget back to FoxtrotRenderer's (in FTCoreEditor).
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		/// @param renderer Renderer providing the graphics device and current render state.
		DX11_API void DrawOnTexture(DX11::DX11Renderer* renderer);
		/// @brief Finishes the rendering pass and restores or presents its target.
		/// @param renderer Renderer providing the graphics device and current render state.
		DX11_API void EndRender(DX11::DX11Renderer* renderer);

		/// @brief Clears transient state before the next processing cycle.
		DX11_API void Reset();

		/// @brief Sets the RGBA color used when clearing the viewport render target.
		DX11_API void SetClearColor(float r, float g, float b, float a);
		/// @brief Sets the RGBA color used when clearing the viewport render target.
		DX11_API void SetClearColor(const float rgba[4]);

	public:
		/// @brief Returns the viewport rtv used by this viewport renderer.
		/// @return Borrowed access to the viewport rtv.
		/// @note Changes through the returned reference affect this object's stored state.
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView>&	  GetViewportRTV() { return mRTV; }
		/// @brief Returns the viewport srv used by this viewport renderer.
		/// @return Borrowed access to the viewport srv.
		/// @note Changes through the returned reference affect this object's stored state.
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView>& GetViewportSRV() { return mSRV; }

	public:
		/// @brief Initializes off-screen texture and render-target state.
		DX11_API ViewportRenderer();
		/// @brief Completes destruction through the object's inheritance hierarchy.
		DX11_API ~ViewportRenderer();

	private:
		Microsoft::WRL::ComPtr<ID3D11Texture2D>			 mRenderTexture;
		Microsoft::WRL::ComPtr<ID3D11RenderTargetView>	 mRTV;
		Microsoft::WRL::ComPtr<ID3D11ShaderResourceView> mSRV;
		Microsoft::WRL::ComPtr<ID3D11DepthStencilView>	 mDSV;
		float											 mClearColor[4];

	private:
		/// @brief Creates a render-target view used to bind a texture for rendering.
		/// @param renderer Renderer providing the graphics device and current render state.
		/// @param width Width of the window, texture, or geometry.
		/// @param height Height of the window, texture, or geometry.
		/// @throws DX11::DX::com_exception If a checked Direct3D operation fails.
		DX11_API void CreateRenderTargetView(DX11::DX11Renderer* renderer, UINT width, UINT height);
	};

	/// @brief Creates an off-screen renderer for a scene viewport.
	/// @return Created viewport renderer instance or resource.
	extern "C" DX11_API ViewportRenderer* CreateViewportRenderer();
    /// @brief Releases a viewport renderer and its associated GPU resources.
    /// @param renderer Renderer providing the graphics device and current render state.
    extern "C" DX11_API void DestroyViewportRenderer(ViewportRenderer* renderer);
    /// @brief Updates the editor gui context used by subsequent operations.
    /// @param context Replacement editor gui context.
    extern "C" DX11_API void SetEditorGuiContext(void* context);
} // namespace DX11

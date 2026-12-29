/*
 * Project: Foxtrot Engine
 * Author: Unattributed
 * Last Updated: 2026-12-29T12:44:52.7265668+09:00
 */
// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Renderer/ViewportRenderer.h"

#include <d3d11.h>
#include <wrl.h>
#include <functional>
#ifdef FOXTROT_EDITOR
	#include <imgui.h>
#endif

#include "Renderer/DX11Renderer.h"
#include "Utility/DX11Utils.h"
#include "Debugging/DX11DebugFuncs.h"
#include "Renderer/IWindow.h"
#include "Renderer/FTRectArea.h"
#include "TemplateFunctions.h"
#include "Manager/DebugShapes.h"

namespace DX11
{
	/// @brief Creates the viewport or resource texture and associated views.
	/// @param renderer Renderer providing the graphics device and current render state.
	/// @param xSize Horizontal extent.
	/// @param ySize Vertical extent.
	void ViewportRenderer::InitializeTexture(DX11Renderer* renderer, float xSize, float ySize)
	{
		// Quantize UI dimensions to whole pixels only within the D3D11 texture limit.
        // These comparisons also reject NaN and infinity before conversion to UINT.
        if (1 <= xSize && xSize <= D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION &&
            1 <= ySize && ySize <= D3D11_REQ_TEXTURE2D_U_OR_V_DIMENSION)
            CreateRenderTargetView(renderer, static_cast<UINT>(xSize), static_cast<UINT>(ySize));
	}

	/// @brief Binds and clears the render target and configures the viewport for a rendering pass.
	/// @param renderer Renderer providing the graphics device and current render state.
	void ViewportRenderer::BeginRender(DX11Renderer* renderer)
	{
        if (mRenderTexture) {
            D3D11_TEXTURE2D_DESC desc{};
            mRenderTexture->GetDesc(&desc);
            renderer->SetViewport(0, 0, static_cast<float>(desc.Width), static_cast<float>(desc.Height));
        }
		if (mRTV)
			renderer->GetContext()
				->ClearRenderTargetView(mRTV.Get(), mClearColor);
		if (mDSV)
			renderer->GetContext()->ClearDepthStencilView(mDSV.Get(), D3D11_CLEAR_DEPTH | D3D11_CLEAR_STENCIL, 1.0f, 0);

		ID3D11RenderTargetView* targetsPrev[] = { mRTV.Get() };
		renderer->GetContext()->OMSetRenderTargets(1, targetsPrev, mDSV.Get());
	}

	/// @brief Provides an empty lifecycle or extension hook for this implementation.
	/// @param renderer Renderer providing the graphics device and current render state.
	void ViewportRenderer::DrawOnTexture(DX11Renderer* renderer)
	{
		// if (!EditorChunkLoader::GetInstance()->IsLoadingChunk())
		//{
		//  EditorSceneManager::GetInstance()->EditorRender(renderer);
		//  DebugShapes::GetInstance()->Render(renderer);
		//  DebugShapes::GetInstance()->RenderCamRect(renderer);
		//  LightManager::GetInstance()->Render(renderer, EditorCamera::GetInstance());
		//}
	}

	/// @brief Finishes the rendering pass and restores or presents its target.
	/// @param renderer Renderer providing the graphics device and current render state.
	void ViewportRenderer::EndRender(DX11Renderer* renderer)
	{
		ID3D11RenderTargetView* nullViews[] = { nullptr };
		renderer->GetContext()->OMSetRenderTargets(1, nullViews, nullptr);
		renderer->GetContext()->OMSetDepthStencilState(nullptr, 0);
	}

	/// @brief Clears transient state before the next processing cycle.
	void ViewportRenderer::Reset()
	{
		mRenderTexture.Reset();
		mRTV.Reset();
		mSRV.Reset();
		mDSV.Reset();
	}

	void ViewportRenderer::SetClearColor(float r, float g, float b, float a)
	{
		mClearColor[0] = r;
		mClearColor[1] = g;
		mClearColor[2] = b;
		mClearColor[3] = a;
	}

	void ViewportRenderer::SetClearColor(const float rgba[4])
	{
		mClearColor[0] = rgba[0];
		mClearColor[1] = rgba[1];
		mClearColor[2] = rgba[2];
		mClearColor[3] = rgba[3];
	}

	/// @brief Creates a render-target view used to bind a texture for rendering.
	/// @param renderer Renderer providing the graphics device and current render state.
	/// @param width Width of the window, texture, or geometry.
	/// @param height Height of the window, texture, or geometry.
	/// @throws DX11::DX::com_exception If a checked Direct3D operation fails.
	void ViewportRenderer::CreateRenderTargetView(DX11Renderer* renderer, UINT width, UINT height)
	{
		Reset();

		////////////////////////////////////////////
		////// Creating Viewport RenderTarget //////
		////////////////////////////////////////////

		// Initialize Texture2D
		D3D11_TEXTURE2D_DESC textureDesc;
		ZeroMemory(&textureDesc, sizeof(textureDesc));

		textureDesc.Width			 = width;
		textureDesc.Height			 = height;
		textureDesc.MipLevels		 = 1;
		textureDesc.ArraySize		 = 1;
		textureDesc.Format			 = DXGI_FORMAT_R32G32B32A32_FLOAT;
		textureDesc.SampleDesc.Count = 1;
		textureDesc.Usage			 = D3D11_USAGE_DEFAULT;
		textureDesc.BindFlags		 = D3D11_BIND_RENDER_TARGET | D3D11_BIND_SHADER_RESOURCE;
		textureDesc.CPUAccessFlags	 = 0;
		textureDesc.MiscFlags		 = 0;

		DX::ThrowIfFailed(renderer->GetDevice()->CreateTexture2D(&textureDesc, NULL, mRenderTexture.GetAddressOf()));

		// Initialize RenderTargetView
		D3D11_RENDER_TARGET_VIEW_DESC renderTargetViewDesc;
		renderTargetViewDesc.Format				= textureDesc.Format;
		renderTargetViewDesc.ViewDimension		= D3D11_RTV_DIMENSION_TEXTURE2D;
		renderTargetViewDesc.Texture2D.MipSlice = 0;

		DX::ThrowIfFailed(
			renderer->GetDevice()->CreateRenderTargetView(
				mRenderTexture.Get(),
				&renderTargetViewDesc,
				mRTV.GetAddressOf()));

		DX::ThrowIfFailed(
			DX11Utils::CreateDepthBuffer(renderer->GetDevice(), width, height, renderer->GetNumQualityLevels(), mDSV));

		renderer->GetDevice()->CreateShaderResourceView(mRenderTexture.Get(), 0, mSRV.GetAddressOf());


	}

	/// @brief Initializes off-screen texture and render-target state.
	/// @note Initializes the :ViewportRenderer base or delegates to its constructor.
	ViewportRenderer::ViewportRenderer()
		: mRenderTexture(nullptr)
		, mRTV(nullptr)
		, mSRV(nullptr)
		, mClearColor{ 0.2f, 0.2f, 0.2f, 0.2f }
	{
	}

	/// @brief Creates an off-screen renderer for a scene viewport.
	/// @return Created viewport renderer instance or resource.
	DX11_API ViewportRenderer* CreateViewportRenderer()
	{
		return DBG_NEW ViewportRenderer;
	}
} // namespace DX11
namespace DX11 {
/// @brief Releases a viewport renderer and its associated GPU resources.
/// @param renderer Renderer providing the graphics device and current render state.
void DestroyViewportRenderer(ViewportRenderer* renderer) { delete renderer; }
/// @brief Updates the editor gui context used by subsequent operations.
/// @param context Replacement editor gui context.
void SetEditorGuiContext(void* context)
{
#ifdef FOXTROT_EDITOR
	ImGui::SetCurrentContext(static_cast<ImGuiContext*>(context));
#else
	(void)context;
#endif
}
}

/// @brief Completes destruction through the object's inheritance hierarchy.
DX11::ViewportRenderer::~ViewportRenderer() = default;

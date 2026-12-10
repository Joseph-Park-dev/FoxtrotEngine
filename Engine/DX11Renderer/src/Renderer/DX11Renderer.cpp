#include <stdexcept>
#include "Renderer/DX11Renderer.h"

#include "Renderer/DX11Window.h"
#include "Utility/DX11Utils.h"
#include "Debugging/DebugMemAlloc.h"
#include "DebugFuncs.h"
#include "Renderer/FTRectArea.h"

namespace DX11
{
	using namespace Core;
	using namespace Math;
	using namespace Microsoft::WRL;

	/// @brief Clears transient state before the next processing cycle.
	void DX11Renderer::Reset()
	{
		if (mContext) { mContext->ClearState(); mContext->Flush(); }
	}

	/// @brief Returns the viewport used by this d3 d11 renderer.
	/// @param outTopLeftX Receives the viewport's horizontal origin.
	/// @param outTopLeftY Receives the viewport's vertical origin.
	/// @param outWidth Receives the viewport width.
	/// @param outHeight Receives the viewport height.
	void DX11Renderer::GetViewport(float& outTopLeftX, float& outTopLeftY, float& outWidth, float& outHeight) const
	{
		outTopLeftX = mViewport->TopLeftX;
		outTopLeftY = mViewport->TopLeftY;
		outWidth	= mViewport->Width;
		outHeight	= mViewport->Height;
	}

	/// @brief Updates the viewport used by subsequent operations.
	/// @param topLeftX Horizontal origin of the viewport or rectangle.
	/// @param topLeftY Vertical origin of the viewport or rectangle.
	/// @param width Width of the window, texture, or geometry.
	/// @param height Height of the window, texture, or geometry.
	void DX11Renderer::SetViewport(float topLeftX, float topLeftY, float width, float height)
	{
		ZeroMemory(mViewport, sizeof(D3D11_VIEWPORT));
		mViewport->TopLeftX = topLeftX;
		mViewport->TopLeftY = topLeftY;
		mViewport->Width	= width;
		mViewport->Height	= height;
		mViewport->MinDepth = 0.0f;
		mViewport->MaxDepth = 1.0f; // Note: important for depth buffering

		if (mContext)
			mContext->RSSetViewports(1, mViewport);
	}

	/// @brief Returns the device used by this d3 d11 renderer.
	/// @return Borrowed access to the device.
	/// @note Changes through the returned reference affect this object's stored state.
	ComPtr<ID3D11Device>&		 DX11Renderer::GetDevice() { return mDevice; }
	/// @brief Returns the context used by this d3 d11 renderer.
	/// @return Borrowed access to the context.
	/// @note Changes through the returned reference affect this object's stored state.
	ComPtr<ID3D11DeviceContext>& DX11Renderer::GetContext() { return mContext; }
	/// @brief Returns the num quality levels used by this d3 d11 renderer.
	/// @return Current num quality levels.
	const unsigned int			 DX11Renderer::GetNumQualityLevels() const { return mNumQualityLevels; }

	/// @brief Returns the viewport used by this d3 d11 renderer.
	/// @return Borrowed access to the viewport.
	D3D11_VIEWPORT* DX11Renderer::GetViewport()
	{
		return mViewport;
	}

	/// @brief Returns the fill mode used by this d3 d11 renderer.
	/// @return Borrowed access to the fill mode.
	const FillMode& DX11Renderer::GetFillMode() const
	{
		return mFillMode;
	}

	/// @brief Updates the fill mode used by subsequent operations.
	/// @param mode Replacement fill mode.
	void DX11Renderer::SetFillMode(const FillMode mode)
	{
		mFillMode = mode;
	}

	/// @brief Initializes the Direct3D device, context, and rendering resources.
	/// @param window Window used by the operation.
	/// @note Initializes the :DX11Renderer base or delegates to its constructor.
	/// @throws std::runtime_error If the operation encounters the failure condition checked by this implementation.
	DX11Renderer::DX11Renderer(Core::IWindow* window)
		: mNumQualityLevels(0)
		, mViewport(DBG_NEW D3D11_VIEWPORT)
		, mFillMode(DX11::FillMode::SOLID)
	{
		if (!Initialize(window)) throw std::runtime_error("Cannot initialize D3D11 renderer");
	}

	/// @brief Releases the resources managed by this instance during destruction.
	DX11Renderer::~DX11Renderer()
	{
		Reset();
		mContext.Reset();
		mDevice.Reset();
		delete mViewport;
	}

	/// @brief Initializes the services and state required before this object's runtime lifecycle begins.
	/// @param window Window used by the operation.
	/// @return True if the operation succeeds or the tested condition holds; otherwise false.
	/// @throws DX11::DX::com_exception If a checked Direct3D operation fails.
	bool DX11Renderer::Initialize(Core::IWindow* window)
	{
		DX11::DX11Window* win			 = static_cast<DX11::DX11Window*>(window);
        RECT client{};
        if (!GetClientRect(win->GetHandle(), &client)) return false;
        UINT renderWidth = static_cast<UINT>(client.right - client.left);
        UINT renderHeight = static_cast<UINT>(client.bottom - client.top);
        win->SetWidth(renderWidth);
        win->SetHeight(renderHeight);

		DX::ThrowIfFailed(
			DX11Utils::CreateDeviceAndContext(
				win->GetHandle(), mDevice, mContext, win->GetSwapChain(), renderWidth, renderHeight, mNumQualityLevels));

		SetViewport(0, 0, static_cast<float>(renderWidth), static_cast<float>(renderHeight));
		return win->InitializeWindowRenderer(this);
	}
} // namespace DX11

// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "ResourceSystem/Shape/FTLine.h"

#include <cstring>

#include "Renderer/D3D11Renderer.h"
#include "Renderer/Camera.h"
#include "ResourceSystem/Mesh/Mesh.h"
#include "Utility/D3D11Utils.h"

namespace D3D11
{
	using namespace Math;
	using Microsoft::WRL::ComPtr;

	void FTLine::Initialize(D3D11Renderer* renderer)
	{
		if (!renderer || !renderer->GetDevice())
			return;

		FTShape::Initialize(renderer);
		mUploadedVertexCapacity = 0;
	}

	FTLine::FTLine()
		: FTShape()
		, mUploadedVertexCapacity(0)
	{
	}

	FTLine::~FTLine() {}

	void FTLine::UploadVertices(D3D11Renderer* renderer, const DebugVertex* vertices, UINT vertexCount)
	{
		if (!renderer || !vertices || vertexCount < 2 || !mMesh)
			return;

		ComPtr<ID3D11Device>&		 device	 = renderer->GetDevice();
		ComPtr<ID3D11DeviceContext>& context = renderer->GetContext();

		if (!mMesh->VertexBuffer || vertexCount > mUploadedVertexCapacity)
		{
			D3D11Utils::CreateVertexBuffer(device, vertices, static_cast<size_t>(vertexCount), mMesh->VertexBuffer);
			mUploadedVertexCapacity = vertexCount;
		}
		else if (mMesh->VertexBuffer)
		{
			D3D11_MAPPED_SUBRESOURCE mapped{};
			const HRESULT			 hr = context->Map(
				mMesh->VertexBuffer.Get(),
				0,
				D3D11_MAP_WRITE_DISCARD,
				0,
				&mapped);
			if (SUCCEEDED(hr))
			{
				memcpy_s(
					mapped.pData,
					static_cast<size_t>(vertexCount) * sizeof(DebugVertex),
					vertices,
					static_cast<size_t>(vertexCount) * sizeof(DebugVertex));
				context->Unmap(mMesh->VertexBuffer.Get(), 0);
			}
		}

		mMesh->VertexCount = vertexCount;
	}

	void FTLine::PrepareForRender(Graphics::ICamera* cameraInst)
	{
		if (!cameraInst)
			return;

		FTMatrix4 identity = FTMatrix4::Identity;
		UpdateVC(identity, cameraInst);
		UpdateGC(cameraInst);
		UpdatePC();
		SetIsActive(true);
	}

	void FTLine::RenderLine(D3D11Renderer* renderer)
	{
		if (!renderer || !mMesh || !mMesh->VertexBuffer || mMesh->VertexCount < 2)
			return;
		if (!mVSCBuf.Get() || !mGSCBuf.Get() || !mPSCBuf.Get())
			return;
		if (!GetIsActive())
			return;

		UINT stride = sizeof(DebugVertex);
		UINT offset = 0;

		UpdateConstantBuffers(renderer->GetDevice(), renderer->GetContext());

		ComPtr<ID3D11DeviceContext>& context = renderer->GetContext();

		ID3D11Buffer* vsConstantBuffers[2] = {
			mVSCBuf.Get(),
			mGSCBuf.Get()
		};
		context->VSSetConstantBuffers(0, 2, vsConstantBuffers);
		context->GSSetShader(nullptr, nullptr, 0);

		context->PSSetConstantBuffers(0, 1, mPSCBuf.GetAddressOf());
		ID3D11Buffer* unboundPixel = nullptr;
		context->PSSetConstantBuffers(1, 1, &unboundPixel);

		context->IASetVertexBuffers(0, 1, mMesh->VertexBuffer.GetAddressOf(), &stride, &offset);
		context->IASetIndexBuffer(nullptr, DXGI_FORMAT_UNKNOWN, 0);
		context->Draw(mMesh->VertexCount, 0);
	}
} // namespace D3D11
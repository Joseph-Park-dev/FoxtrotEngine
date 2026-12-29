/*
 * Project: Foxtrot Engine
 * Author: Unattributed
 * Last Updated: 2026-12-29T13:10:05.8493234+09:00
 */
// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Manager/DebugShapes.h"

#include <cstring>

#include "Debugging/DebugMemAlloc.h"
#include <wrl.h>
#include <d3d11.h>

#include "Utility/DX11Utils.h"
#include "Renderer/DX11Renderer.h"
#include "ResourceSystem/Shape/FTRectangle.h"
#include "ResourceSystem/Shape/FTLine.h"
#include "ResourceSystem/Shape/FTShape.h"
#include "ResourceSystem/Mesh/Vertex.h"
#include "FileSystem/NullKeys.h"
#include "FileSystem/GraphicsPluginId.h"
#include "FTDS/Dynamic/DynamicArray.h"
#include "Manager/ResourceManager.h"
#include "Manager/PluginManager.h"
#include "ResourceSystem/DX11PSO.h"
#include "Plugin/IPlugin.h"
#include "Renderer/ICamera.h"

namespace DX11
{
	using namespace Common;
	using namespace Core;
	using namespace Renderer;
	using Microsoft::WRL::ComPtr;

	struct PendingLine
	{
		Math::FTVector3 startPos;
		Math::FTVector3 endPos;
		Math::FTVector3 color;
	};

	struct DebugShapesLineState
	{
		Common::FTDS::DynamicArray<PendingLine>* pendingLines;
		Common::FTDS::DynamicArray<DebugVertex>* lineVertices;
		FTLine*									 lineBatch;

		DebugShapesLineState()
			: pendingLines(DBG_NEW Common::FTDS::DynamicArray<PendingLine>)
			, lineVertices(DBG_NEW Common::FTDS::DynamicArray<DebugVertex>)
			, lineBatch(DBG_NEW FTLine)
		{
		}

		~DebugShapesLineState()
		{
			delete lineBatch;
			delete lineVertices;
			delete pendingLines;
		}
	};

	DebugShapes::DebugShapes()
		: mShapes(DBG_NEW Common::FTDS::DynamicArray<FTShape*>)
		, mLineState(DBG_NEW DebugShapesLineState)
		, mRenderer(nullptr)
		, mCamera(nullptr)
		, mShapePSO(nullptr)
		, mLinePSO(nullptr)
		, mLineBatchInitialized(false)
		, mShapePsoLookupAttempted(false)
		, mLinePsoLookupAttempted(false)
	{
	}

	DebugShapes::~DebugShapes()
	{
		DeleteAll();
		delete mLineState;
		delete mShapes;
	}

	DX11_API FTRectangle* DebugShapes::AddRectangle()
	{
		FTRectangle* rect = DBG_NEW FTRectangle;
		if (mRenderer)
			rect->Initialize(mRenderer);
		AddShape(rect);
		return rect;
	}

	DX11_API void DebugShapes::DrawLine(const Math::FTVector3& startPos, const Math::FTVector3& endPos, const Math::FTVector3& color)
	{
		if (!mLineState || !mLineState->pendingLines)
			return;

		PendingLine line{};
		line.startPos = startPos;
		line.endPos	  = endPos;
		line.color	  = color;
		mLineState->pendingLines->PushBack(line);
	}

	void DebugShapes::BindRenderer(DX11Renderer* renderer)
	{
		if (renderer)
			mRenderer = renderer;

		if (!mLineBatchInitialized && mLineState && mLineState->lineBatch && mRenderer)
		{
			mLineState->lineBatch->Initialize(mRenderer);
			mLineBatchInitialized = true;
		}
	}

	void DebugShapes::TryResolvePSOs()
	{
		ResourceManager* resources = ResourceManager::GetInstance();
		if (!resources)
			return;

		if (!mShapePSO && !mShapePsoLookupAttempted)
		{
			mShapePsoLookupAttempted = true;
			mShapePSO				 = resources->GetPSO(DEBUG_SHAPE_PSO);
		}
		if (!mLinePSO && !mLinePsoLookupAttempted)
		{
			mLinePsoLookupAttempted = true;
			mLinePSO				= resources->GetPSO(DEBUG_LINE_PSO);
		}
	}

	void DebugShapes::ResolvePSOsAfterResourcesLoaded()
	{
		if (!mShapePSO)
			mShapePsoLookupAttempted = false;
		if (!mLinePSO)
			mLinePsoLookupAttempted = false;
		TryResolvePSOs();
	}

	void DebugShapes::Initialize(DX11Renderer* renderer)
	{
		BindRenderer(renderer);
		// ResourceManager resolves the debug PSOs after loading the default shaders.
		mCamera = ResolveGameCamera();
	}

	ICamera* DebugShapes::ResolveGameCamera()
	{
		Common::FTDS::HashMap<Common::FTDS::String, Common::IPlugin*>* plugins = GetAvailablePlugins();
		if (!plugins)
			return nullptr;

		for (auto iter = plugins->Begin(); iter != plugins->End(); ++iter)
		{
			if (!*iter || !Common::IsGraphicsPluginRegistryKey((*iter)->Key()))
				continue;

			Common::IPlugin* graphics = (*iter)->Value();
			if (!graphics)
				return nullptr;

			return static_cast<ICamera*>(graphics->QueryInterface(GAME_CAMERA_INTERFACE));
		}

		return nullptr;
	}

	DX11_API void DebugShapes::ClearFrameLines()
	{
		if (!mLineState || !mLineState->pendingLines)
			return;

		mLineState->pendingLines->Clear();
	}

	void DebugShapes::RenderQueuedLines(DX11Renderer* renderer, Renderer::ICamera* camera)
	{
		if (!renderer || !mLineState)
			return;

		Common::FTDS::DynamicArray<PendingLine>* pendingLines = mLineState->pendingLines;
		Common::FTDS::DynamicArray<DebugVertex>* lineVertices = mLineState->lineVertices;
		FTLine*									 lineBatch	 = mLineState->lineBatch;

		if (!pendingLines || !lineVertices || !lineBatch || pendingLines->GetSize() < 1)
			return;

		BindRenderer(renderer);
		if (!mLinePSO)
			TryResolvePSOs();

		const size_t segmentCount = pendingLines->GetSize();
		lineVertices->Clear();
		lineVertices->Reserve(segmentCount * 2);

		for (size_t i = 0; i < segmentCount; ++i)
		{
			const PendingLine& line = pendingLines->At(i);

			DebugVertex start{};
			start.position = line.startPos;
			start.color		= line.color;

			DebugVertex end{};
			end.position = line.endPos;
			end.color	 = line.color;

			lineVertices->PushBack(start);
			lineVertices->PushBack(end);
		}

		if (lineVertices->GetSize() < 2)
			return;

		Renderer::ICamera* passCamera = camera;
		if (!passCamera)
			passCamera = ResolveGameCamera();
		if (!passCamera)
			return;

		lineBatch->UploadVertices(
			renderer,
			&lineVertices->At(0),
			static_cast<UINT>(lineVertices->GetSize()));
		lineBatch->PrepareForRender(passCamera);

		if (!mLinePSO)
			return;

		mLinePSO->SetToPipeline(renderer->GetContext());
		lineBatch->RenderLine(renderer);
		renderer->GetContext()->GSSetShader(nullptr, nullptr, 0);
	}

	void DebugShapes::Render(DX11Renderer* renderer, Renderer::ICamera* camera)
	{
		if (!renderer)
			return;

		BindRenderer(renderer);
		if (mShapes && mShapes->GetSize() > 0)
		{
			if (!mShapePSO)
				TryResolvePSOs();
			if (!mShapePSO)
				return;

			mShapePSO->SetToPipeline(renderer->GetContext());

			for (auto iter = mShapes->Begin(); iter != mShapes->End(); ++iter)
				(*iter)->Render(renderer);

			renderer->GetContext()->GSSetShader(nullptr, nullptr, 0);
		}

		RenderQueuedLines(renderer, camera);
	}

	void DebugShapes::AddShape(FTShape* shape)
	{
		mShapes->PushBack(shape);
	}

	void DebugShapes::RemoveShape(FTShape* shape)
	{
		int pos = mShapes->Find(shape);
		if (pos != Common::ChunkKey::NullVal::INVALID_IDX)
		{
			size_t	 idx   = static_cast<size_t>(pos);
			FTShape* entry = mShapes->At(idx);
			delete entry;
			entry = nullptr;
			mShapes->Erase(idx);
		}
	}

	void DebugShapes::DeleteAll()
	{
		if (mLineState)
		{
			if (mLineState->pendingLines)
				mLineState->pendingLines->ReleaseStorageForShutdown();
			if (mLineState->lineVertices)
				mLineState->lineVertices->ReleaseStorageForShutdown();
		}

		if (!mShapes || mShapes->GetSize() < 1)
			return;

		for (auto iter = mShapes->Begin(); iter != mShapes->End(); ++iter)
		{
			delete (*iter);
			(*iter) = nullptr;
		}
		mShapes->ReleaseStorageForShutdown();
	}

	DebugShapes* DebugShapes::mInstance = nullptr;

	DX11_API DebugShapes* DebugShapes::GetInstance()
	{
		if (!mInstance)
			mInstance = DBG_NEW DebugShapes();
		return mInstance;
	}

	DX11_API void DebugShapes::Destroy()
	{
		delete mInstance;
		mInstance = nullptr;
	}
} // namespace DX11

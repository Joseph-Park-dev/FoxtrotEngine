// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Component/BoxCollider2D.h"
#include "Plugin/Physics2D.h"

#include "Actor/ActorData.h"
#include "Actor/IActor.h"
#include "Actor/Transform.h"
#include "Component/Rigidbody2D.h"
#include "Core/FTCore.h"
#include "Debugging/DebugMemAlloc.h"
#include "FileSystem/FileIOHelper.h"
#include "FTDS/Dynamic/DynamicArray.h"
#include "TemplateFunctions.h"

#ifdef FOXTROT_EDITOR
	#include "Core/InterfaceAliases.h"
	#include "Renderer/D3D11Renderer.h"
	#include "ResourceSystem/Shape/FTRectangle.h"
	#include "ResourceSystem/Mesh/Mesh.h"
	#include "Manager/DebugShapes.h"
	#include "Plugin/ICommandHistory.h"
	#include "Debugging/D3D11DebugFuncs.h"
#endif

namespace Physics2D
{
	const Math::FTVector2 BoxCollider2D::GetScale() const
	{
		return mScale;
	}

	void BoxCollider2D::SetScale(Math::FTVector2 scale)
	{
		mScale = scale;
	}

	void BoxCollider2D::Setup()
	{
		mRigidbody = GetOwner() ? GetOwner()->GetComponent<Rigidbody2D>() : nullptr;
		Collider2D::Setup();
	}

	void BoxCollider2D::Initialize()
	{
		if (b2Shape_IsValid(GetShapeID()))
			return;

		if (!mRigidbody && GetOwner())
			mRigidbody = GetOwner()->GetComponent<Rigidbody2D>();

		if (mRigidbody && b2Body_IsValid(mRigidbody->GetBodyID()) && GetOwner()->GetTransform())
		{
			b2ShapeDef polygonShapeDef = b2DefaultShapeDef();
			ConfigureShapeDefFromOwner(polygonShapeDef);

			b2Polygon polygon = MakePolygon();
			GetShapeID()	  = b2CreatePolygonShape(mRigidbody->GetBodyID(), &polygonShapeDef, &polygon);
			BindShapeToCollider(GetShapeID());
		}
		Collider2D::Initialize();
	}

	void BoxCollider2D::Render(Graphics::IRenderer* renderer, Graphics::ICamera* camInst)
	{
#ifdef FOXTROT_EDITOR
		SyncDebugRect(renderer, camInst);
#else
		(void)renderer;
		(void)camInst;
#endif
	}

	BoxCollider2D::BoxCollider2D(Common::IActor* owner)
		: Collider2D(owner)
		, mScale(1.f, 1.f)
		, mRigidbody(nullptr)
#ifdef FOXTROT_EDITOR
		, mDebugRect(D3D11::DebugShapes::GetInstance()->AddRectangle())
		, mDebugGpuFailed(false)
#endif
	{
	}

	BoxCollider2D::~BoxCollider2D()
	{
		if (b2Shape_IsValid(GetShapeID()))
			b2DestroyShape(GetShapeID(), true);
	}

	void BoxCollider2D::CloneTo(Common::IActor* actor)
	{
		BoxCollider2D* newComp = DBG_NEW BoxCollider2D(actor);
#ifdef FOXTROT_EDITOR
		newComp->SetShowDebugShape(IsShowingDebugShape());
#endif
		newComp->SetOffsetPos(GetOffsetPos());
		newComp->mScale = mScale;

		if (actor && actor->GetComponents())
			actor->GetComponents()->PushBack(newComp);
	}

	void BoxCollider2D::SaveProperties(std::ofstream& ofs)
	{
		Collider2D::SaveProperties(ofs);
		Common::FileIOHelper::SaveVector2(ofs, ChunkKey::BoxCollider2D::COLLIDER_SCALE, mScale);
	}

	void BoxCollider2D::LoadProperties(std::ifstream& ifs)
	{
		Collider2D::LoadProperties(ifs);
		Common::FileIOHelper::LoadVector2(ifs, ChunkKey::BoxCollider2D::COLLIDER_SCALE, mScale);
	}

	bool BoxCollider2D::RigidBodyExists()
	{
		return mRigidbody != nullptr;
	}

	void BoxCollider2D::ComputeWorldVerticalBoundsFallback(float& minY, float& maxY) const
	{
		float halfWidth	 = Math::Abs(mScale.x) * 0.5f;
		float halfHeight = Math::Abs(mScale.y) * 0.5f;
		if (GetOwner() && GetOwner()->GetTransform())
		{
			const Math::FTVector3& ownerScale = GetOwner()->GetTransform()->GetWorldScale();
			halfWidth *= Math::Abs(ownerScale.x);
			halfHeight *= Math::Abs(ownerScale.y);
		}

		const Math::FTVector2 center = GetFinalPosition();
		float				  angle	 = 0.f;
		if (GetOwner() && GetOwner()->GetTransform())
			angle = GetOwner()->GetTransform()->GetWorldRotation().z;

		const float c = Math::Cos(angle);
		const float s = Math::Sin(angle);
		const float localCorners[4][2] = {
			{ -halfWidth, -halfHeight },
			{ halfWidth, -halfHeight },
			{ halfWidth, halfHeight },
			{ -halfWidth, halfHeight },
		};

		minY = center.y;
		maxY = center.y;
		for (int i = 0; i < 4; ++i)
		{
			const float localX = localCorners[i][0];
			const float localY = localCorners[i][1];
			const float worldY = center.y + localX * s + localY * c;
			if (worldY < minY)
				minY = worldY;
			if (worldY > maxY)
				maxY = worldY;
		}
	}

	Math::FTVector2 BoxCollider2D::GetRightEdgeNormalWorld()
	{
		const Common::IActor* owner = GetOwner();
		if (!owner)
			return Math::FTVector2::UnitX;

		if (!mRigidbody || !b2Body_IsValid(mRigidbody->GetBodyID()))
		{
			const float fallbackAngle =
				owner->GetTransform() ? owner->GetTransform()->GetWorldRotation().z : 0.f;
			return Math::FTVector2(Math::Cos(fallbackAngle), Math::Sin(fallbackAngle));
		}

		const b2BodyId bodyId	 = mRigidbody->GetBodyID();
		const float	   bodyAngle = b2Rot_GetAngle(b2Body_GetRotation(bodyId));

		const b2ShapeId& shapeId = GetShapeID();
		if (!b2Shape_IsValid(shapeId))
			return Math::FTVector2(Math::Cos(bodyAngle), Math::Sin(bodyAngle));

		const b2Polygon polygon = b2Shape_GetPolygon(shapeId);
		if (polygon.count <= 0)
			return Math::FTVector2(Math::Cos(bodyAngle), Math::Sin(bodyAngle));

		int	  bestIndex = 0;
		float bestDot	= -2.f;
		for (int i = 0; i < polygon.count; ++i)
		{
			const float dotRight = polygon.normals[i].x;
			if (dotRight > bestDot)
			{
				bestDot	  = dotRight;
				bestIndex = i;
			}
		}

		const b2Vec2&	local = polygon.normals[bestIndex];
		const float		c	  = Math::Cos(bodyAngle);
		const float		s	  = Math::Sin(bodyAngle);
		Math::FTVector2 world;
		world.x = local.x * c - local.y * s;
		world.y = local.x * s + local.y * c;
		if (world.LengthSq() > 0.f)
			world.Normalize();
		else
			world = Math::FTVector2(Math::Cos(bodyAngle), Math::Sin(bodyAngle));
		return world;
	}

	b2Polygon BoxCollider2D::MakePolygon()
	{
		float halfWidth	 = Math::Abs(mScale.x) * 0.5f;
		float halfHeight = Math::Abs(mScale.y) * 0.5f;
		if (GetOwner() && GetOwner()->GetTransform())
		{
			const Math::FTVector3& ownerScale = GetOwner()->GetTransform()->GetWorldScale();
			halfWidth *= Math::Abs(ownerScale.x);
			halfHeight *= Math::Abs(ownerScale.y);
		}

		const Math::FTVector2 offset = GetOffsetPos();
		return b2MakeOffsetBox(halfWidth, halfHeight, b2Vec2{ offset.x, offset.y }, b2MakeRot(0.f));
	}

	void BoxCollider2D::ApplyPolygon()
	{
		if (!b2Shape_IsValid(GetShapeID()))
			return;

		b2Polygon polygon = MakePolygon();
		b2Shape_SetPolygon(GetShapeID(), &polygon);
	}

#ifdef FOXTROT_EDITOR
	void BoxCollider2D::SyncDebugRect(Graphics::IRenderer* renderer, Graphics::ICamera* camInst)
	{
		if (mDebugGpuFailed)
			return;

		if (!mDebugRect || !mDebugRect->GetMesh() || !mDebugRect->GetMesh()->VertexBuffer)
			return;

		mDebugRect->SetIsActive(true);

		if (!GetOwner() || !GetOwner()->GetTransform())
			return;

		Core::Transform*	   transform = GetOwner()->GetTransform();
		const Math::FTVector2  offset	 = GetOffsetPos();
		const Math::FTVector3& worldPos	 = transform->GetWorldPosition();
		const Math::FTVector3  worldRot	 = transform->GetWorldRotation();
		Math::FTVector3		   pos		 = worldPos;
		float				   bodyAngle = worldRot.z;

		if (mRigidbody && b2Body_IsValid(mRigidbody->GetBodyID()))
		{
			if (!Core::FTCore::GetInstance()->GetIsUpdating())
			{
				b2Body_SetTransform(
					mRigidbody->GetBodyID(),
					b2Vec2{ worldPos.x, worldPos.y },
					b2MakeRot(bodyAngle));
			}

			bodyAngle				= b2Rot_GetAngle(b2Body_GetRotation(mRigidbody->GetBodyID()));
			const b2Pos shapeCenter = b2Body_GetWorldPoint(mRigidbody->GetBodyID(), b2Vec2{ offset.x, offset.y });
			pos.x					= static_cast<float>(shapeCenter.x);
			pos.y					= static_cast<float>(shapeCenter.y);
		}
		else
		{
			const float cosine = Math::Cos(bodyAngle);
			const float sine   = Math::Sin(bodyAngle);
			pos.x += offset.x * cosine - offset.y * sine;
			pos.y += offset.x * sine + offset.y * cosine;
		}

		// DebugShapeVS builds the quad from one matrix column. A non-uniform scale
		// bends that column, so only the body yaw goes into the matrix.
		const Math::FTVector3  boxRot(0.f, 0.f, bodyAngle);
		const Math::FTVector3& worldScale = transform->GetWorldScale();
		const Math::FTVector3  scale(
			Math::Abs(worldScale.x * mScale.x),
			Math::Abs(worldScale.y * mScale.y),
			1.f);
		UpdateDebugShapes(pos, boxRot, scale, camInst);
	}

	void BoxCollider2D::EditorUpdate(float deltaTime)
	{
	}

	void BoxCollider2D::EditorRender(Graphics::IRenderer* renderer, Graphics::ICamera* camInst)
	{
		SyncDebugRect(renderer, camInst);
	}

	void BoxCollider2D::EditorUIUpdate()
	{
		Collider2D::EditorUIUpdate();
		UpdateScale();
	}

	void BoxCollider2D::UpdateDebugShapes(Math::FTVector3 pos, Math::FTVector3 rot, Math::FTVector3 scale, Graphics::ICamera* cameraInst)
	{
		if (!mDebugRect)
			return;

		if (mDebugRect->GetIsActive())
		{
			mDebugRect->UpdateModelMatrix(pos, rot, Math::FTVector3(1.f, 1.f, 1.f));
			mDebugRect->GetGSCData().size = Math::FTVector2(scale.x, scale.y);
			mDebugRect->UpdateGC(cameraInst);
			mDebugRect->UpdatePC();
		}
	}

	void BoxCollider2D::ToggleDebugShape()
	{
		Collider2D::ToggleDebugShape();
	}

	void BoxCollider2D::UpdateScale()
	{
		Math::FTVector2 updatedVal = GetScale();
		Editor::GetCommandHistory()->UpdateVector2Value("Scale", updatedVal, Editor::FLOATMOD_SPEED);
		if (mScale != updatedVal)
		{
			mScale = updatedVal;
			if (mScale.x <= 0.f || mScale.y <= 0.f || !GetOwner() || !GetOwner()->GetTransform())
				return;

			ApplyPolygon();
		}
	}
#endif
} // namespace Physics2D

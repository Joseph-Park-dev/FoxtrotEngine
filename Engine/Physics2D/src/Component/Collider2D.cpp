// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Component/Collider2D.h"
#include "Component/Rigidbody2D.h"
#include "Plugin/Physics2D.h"

#include "Actor/IActor.h"
#include "Actor/Transform.h"
#include "box2d/id.h"
#include "Debugging/DebugMemAlloc.h"
#include "FileSystem/FileIOHelper.h"
#include "FTDS/Dynamic/DynamicArray.h"
#include "Manager/SceneManager.h"
#include "Scene/Scene.h"

#ifdef FOXTROT_EDITOR
	#include "Plugin/ICommandHistory.h"
#endif

namespace Physics2D
{
	Common::IActor* Collider2D::GetOwner()
	{
		return mOwner;
	}

	Common::IActor* Collider2D::GetOwner() const
	{
		return mOwner;
	}

	b2ShapeId& Collider2D::GetShapeID()
	{
		return mShapeID;
	}

	Math::FTVector2 Collider2D::GetOffsetPos() const
	{
		return mOffset;
	}

	Math::FTVector2 Collider2D::GetFinalPosition() const
	{
		return mFinalPosition;
	}

	CollisionStatesMap& Collider2D::GetCollisionStates()
	{
		return mCollisionStates;
	}

	void Collider2D::BeginContactFrame()
	{
		for (auto iter = mCollisionStates.begin(); iter != mCollisionStates.end();)
		{
			if (iter->second == CollisionState::Exit)
			{
				iter = mCollisionStates.erase(iter);
				continue;
			}
			if (iter->second == CollisionState::Enter)
				iter->second = CollisionState::Stay;
			++iter;
		}
	}

	void Collider2D::NoteContact(int otherActorId, CollisionState state)
	{
		mCollisionStates[otherActorId] = state;
	}

	Common::IActor* Collider2D::FindContactActorByTag(const char* tagName, Common::IActor* ignore) const
	{
		if (!tagName)
			return nullptr;

		Core::Scene* active	 = Core::GetActiveScene();
		Core::Scene* runtime = Core::SceneManager::GetInstance() ? Core::SceneManager::GetInstance()->GetCurrentScene() : nullptr;
		if (!active && !runtime)
			return nullptr;

		for (const auto& entry : mCollisionStates)
		{
			if (entry.second == CollisionState::Exit)
				continue;

			Common::IActor* actor = active ? active->FindActor(entry.first) : nullptr;
			if (!actor && runtime && runtime != active)
				actor = runtime->FindActor(entry.first);
			if (actor && actor != ignore && actor->CompareTag(tagName))
				return actor;
		}
		return nullptr;
	}

	bool Collider2D::HasContactWithTag(const char* tagName) const
	{
		return FindContactActorByTag(tagName) != nullptr;
	}

	Math::FTVector2& Collider2D::GetOffsetPosRef()
	{
		return mOffset;
	}

	void Collider2D::SetOffsetPos(Math::FTVector2 offsetPos)
	{
		mOffset = offsetPos;
	}

	void Collider2D::GetWorldVerticalBoundsForOneWay(float& minY, float& maxY) const
	{
		GetWorldVerticalBounds(minY, maxY);
	}

	void Collider2D::ConfigureShapeDefFromOwner(b2ShapeDef& shapeDef) const
	{
		if (!GetOwner())
			return;

		const int tag = GetOwner()->GetTag();
		shapeDef.filter.categoryBits =
			(0 <= tag && tag < 64) ? (1ULL << static_cast<unsigned>(tag)) : 1ULL;

		Rigidbody2D* rb = GetOwner()->GetComponent<Rigidbody2D>();
		const bool	 dynamicBody =
			rb && b2Body_IsValid(rb->GetBodyID()) && b2Body_GetType(rb->GetBodyID()) == b2_dynamicBody;
		if (GetOwner()->CompareTag("Platform") || dynamicBody)
			shapeDef.enablePreSolveEvents = true;

		shapeDef.enableContactEvents = true;
	}

	void Collider2D::BindShapeToCollider(b2ShapeId shapeId)
	{
		if (!b2Shape_IsValid(shapeId))
			return;
		b2Shape_SetUserData(shapeId, this);
		b2Shape_EnableContactEvents(shapeId, true);
	}

	void Collider2D::GetWorldVerticalBounds(float& minY, float& maxY) const
	{
		if (b2Shape_IsValid(mShapeID))
		{
			const b2AABB bounds = b2Shape_GetBounds(mShapeID);
			minY				= bounds.lowerBound.y;
			maxY				= bounds.upperBound.y;
			return;
		}

		ComputeWorldVerticalBoundsFallback(minY, maxY);
	}

	float Collider2D::GetBottomYWorld() const
	{
		float minY = 0.f;
		float maxY = 0.f;
		GetWorldVerticalBounds(minY, maxY);
		return minY;
	}

	float Collider2D::GetBoundsHeightWorld() const
	{
		float minY = 0.f;
		float maxY = 0.f;
		GetWorldVerticalBounds(minY, maxY);
		return maxY - minY;
	}

	bool Collider2D::RaycastHasColliderBelow(float sensorLength) const
	{
		if (sensorLength <= 0.f || !Rigidbody2D::IsPhysicsWorldValid())
			return false;

		float		  minY	 = GetBottomYWorld();
		float		  centerX = GetFinalPosition().x;
		const b2ShapeId shapeId = mShapeID;

		if (b2Shape_IsValid(shapeId))
		{
			const b2AABB bounds = b2Shape_GetBounds(shapeId);
			centerX				= (bounds.lowerBound.x + bounds.upperBound.x) * 0.5f;
			minY				= bounds.lowerBound.y;
		}

		const b2Vec2	 translation = { 0.f, -sensorLength };
		const b2QueryFilter filter	   = b2DefaultQueryFilter();
		const b2RayResult result = b2World_CastRayClosest(
			GetPhysics2DWorldID(),
			b2Pos{ centerX, minY },
			translation,
			filter);

		if (!result.hit)
			return false;

		if (b2Shape_IsValid(shapeId) && B2_ID_EQUALS(result.shapeId, shapeId))
			return false;

		return true;
	}

	void Collider2D::ComputeWorldVerticalBoundsFallback(float& minY, float& maxY) const
	{
		const float y = GetFinalPosition().y;
		minY		  = y;
		maxY		  = y;
	}

	void Collider2D::Initialize()
	{
	}

	void Collider2D::Setup()
	{
	}

	void Collider2D::ProcessInput(InputSystem::IInputDevice* inputDevice)
	{
		(void)inputDevice;
	}

	void Collider2D::Update(float deltaTime)
	{
		(void)deltaTime;
	}

	void Collider2D::LateUpdate(float deltaTime)
	{
		(void)deltaTime;
		if (!GetOwner() || !GetOwner()->GetTransform())
			return;

		const Math::FTVector3& ownerPos = GetOwner()->GetTransform()->GetWorldPosition();
		mFinalPosition					= Math::FTVector2(ownerPos.x, ownerPos.y) + mOffset;
	}

	void Collider2D::Render(Renderer::IRenderer* renderer, Renderer::ICamera* camInst)
	{
		(void)renderer;
		(void)camInst;
	}

	Collider2D::Collider2D(Common::IActor* owner)
		: mOwner(owner)
		, mShapeID(b2_nullShapeId)
		, mOffset(0.f, 0.f)
		, mFinalPosition(0.f, 0.f)
#ifdef FOXTROT_EDITOR
		, mShowDebugShape(false)
#endif
	{
		RegisterOwnedComponent(this);
	}

	Collider2D::Collider2D(const Collider2D& origin)
		: mOwner(origin.mOwner)
		, mShapeID(b2_nullShapeId)
		, mOffset(origin.mOffset)
		, mFinalPosition(origin.mFinalPosition)
#ifdef FOXTROT_EDITOR
		, mShowDebugShape(origin.mShowDebugShape)
#endif
	{
	}

	Collider2D::~Collider2D()
	{
		UnregisterOwnedComponent(this);
		if (b2Shape_IsValid(mShapeID))
			b2DestroyShape(mShapeID, true);
	}

	void Collider2D::CloneTo(Common::IActor* actor)
	{
		Collider2D* newCollider = DBG_NEW Collider2D(actor);
		newCollider->mOffset	= mOffset;
		if (actor && actor->GetComponents())
			actor->GetComponents()->PushBack(newCollider);
	}

	void Collider2D::SaveProperties(std::ofstream& ofs)
	{
#ifdef FOXTROT_EDITOR
		Common::FileIOHelper::SaveBool(ofs, ChunkKey::Collider2D::SHOW_DEBUG_SHAPE, mShowDebugShape);
#endif
		Common::FileIOHelper::SaveVector2(ofs, ChunkKey::Collider2D::OFFSET, mOffset);
	}

	void Collider2D::LoadProperties(std::ifstream& ifs)
	{
#ifdef FOXTROT_EDITOR
		Common::FileIOHelper::LoadBool(ifs, ChunkKey::Collider2D::SHOW_DEBUG_SHAPE, mShowDebugShape);
#endif
		Common::FileIOHelper::LoadVector2(ifs, ChunkKey::Collider2D::OFFSET, mOffset);
	}

#ifdef FOXTROT_EDITOR
	void Collider2D::SetShowDebugShape(bool isShowing)
	{
		mShowDebugShape = isShowing;
	}

	void Collider2D::EditorUpdate(float deltaTime)
	{
		(void)deltaTime;
	}

	void Collider2D::EditorRender(Renderer::IRenderer* renderer, Renderer::ICamera* camInst)
	{
		(void)renderer;
		(void)camInst;
	}

	void Collider2D::EditorUIUpdate()
	{
		ToggleDebugShape();
		UpdateOffsetPos();
	}

	void Collider2D::UpdateOffsetPos()
	{
		Math::FTVector2 updatedVal = GetOffsetPos();
		Editor::GetCommandHistory()->UpdateVector2Value("Offset Position", updatedVal, Editor::FLOATMOD_SPEED);
		mOffset = updatedVal;
	}

	void Collider2D::ToggleDebugShape()
	{
		Editor::GetCommandHistory()->UpdateBoolValue("Show Debug Shape", mShowDebugShape);
	}

	bool Collider2D::IsShowingDebugShape()
	{
		return mShowDebugShape;
	}
#endif
} // namespace Physics2D

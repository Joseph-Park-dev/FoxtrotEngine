// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Base class for all 2D Collider Components.
/// </summary>

#pragma once
#include "Component/IComponent.h"

#include "Plugin/Physics2DExports.h"

#include "box2d/box2d.h"
#include "FTMath.h"

#include <unordered_map>

namespace Physics2D
{
	enum class CollisionState
	{
		Enter,
		Stay,
		Exit
	};

	using CollisionStatesMap = std::unordered_map<int32_t, CollisionState>;

	namespace ChunkKey
	{
		namespace Collider2D
		{
			constexpr const char* SHOW_DEBUG_SHAPE = "Show Debug Shape";
			constexpr const char* OFFSET		   = "Offset";
		} // namespace Collider2D
	} // namespace ChunkKey

	class Collider2D : public Common::IComponent
	{
	public:
		const char* GetName() override
		{
			return "Collider2D";
		}

		Common::IActor* GetOwner() override;
		Common::IActor* GetOwner() const;

	public:
		PHYSICS2D_API b2ShapeId&			GetShapeID();
		Math::FTVector2		GetOffsetPos() const;
		Math::FTVector2&	GetOffsetPosRef();
		PHYSICS2D_API Math::FTVector2		GetFinalPosition() const;
		CollisionStatesMap& GetCollisionStates();

		/// @brief Ages Enter to Stay and drops Exit before new contact events are applied.
		PHYSICS2D_API void BeginContactFrame();
		/// @brief Records a contact against the other actor id.
		PHYSICS2D_API void NoteContact(int otherActorId, CollisionState state);
		/// @brief Returns a contacting actor whose tag matches, or nullptr.
		PHYSICS2D_API Common::IActor* FindContactActorByTag(const char* tagName, Common::IActor* ignore = nullptr) const;
		/// @brief True when any current contact actor matches the tag.
		PHYSICS2D_API bool HasContactWithTag(const char* tagName) const;

		void SetOffsetPos(Math::FTVector2 offsetPos);

		/// <summary>
		/// World-space Y of the collider AABB bottom edge.
		/// </summary>
		PHYSICS2D_API float GetBottomYWorld() const;

		/// <summary>
		/// Full vertical extent of the collider AABB in world space.
		/// </summary>
		PHYSICS2D_API float GetBoundsHeightWorld() const;

		/// <summary>
		/// Downward ray from this collider's bottom center; returns true if another shape is hit (not this collider).
		/// </summary>
		PHYSICS2D_API bool RaycastHasColliderBelow(float sensorLength) const;

		/// @brief World-space vertical bounds for one-way platform collision tests.
		PHYSICS2D_API void GetWorldVerticalBoundsForOneWay(float& minY, float& maxY) const;

	protected:
		void ConfigureShapeDefFromOwner(b2ShapeDef& shapeDef) const;
		void BindShapeToCollider(b2ShapeId shapeId);

	public:
		virtual void Initialize() override;
		void		 Setup() override;
		void		 ProcessInput(InputSystem::IInputDevice* inputDevice) override;
		void		 Update(float deltaTime) override;
		void		 LateUpdate(float deltaTime) override;
		virtual void Render(Renderer::IRenderer* renderer, Renderer::ICamera* camInst) override;

	public:
		explicit Collider2D(Common::IActor* owner);
		Collider2D(const Collider2D& origin);
		~Collider2D() override;

		void CloneTo(Common::IActor* actor) override;

	public:
		void SaveProperties(std::ofstream& ofs) override;
		void LoadProperties(std::ifstream& ifs) override;

#ifdef FOXTROT_EDITOR
	protected:
		bool IsShowingDebugShape();

		void SetShowDebugShape(bool isShowing);

	public:
		void EditorUpdate(float deltaTime) override;
		void EditorRender(Renderer::IRenderer* renderer, Renderer::ICamera* camInst) override;
		void EditorUIUpdate() override;

	protected:
		virtual void ToggleDebugShape();

	private:
		void UpdateOffsetPos();
#endif

	protected:
		Common::IActor* mOwner;

		virtual void ComputeWorldVerticalBoundsFallback(float& minY, float& maxY) const;

	private:
		void GetWorldVerticalBounds(float& minY, float& maxY) const;

	private:
		b2ShapeId		   mShapeID;
		Math::FTVector2	   mOffset;
		Math::FTVector2	   mFinalPosition;
		CollisionStatesMap mCollisionStates;

#ifdef FOXTROT_EDITOR
		bool mShowDebugShape;
#endif // FOXTROT_EDITOR
	};
} // namespace Physics2D

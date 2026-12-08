// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Component/Collider2D.h"
#include "Component/Rigidbody2D.h"

#include "Actor/IActor.h"

namespace Physics2D
{
	namespace
	{
		constexpr const char* PLATFORM_TAG = "Platform";

		Collider2D* ColliderFromShape(b2ShapeId shapeId)
		{
			if (!b2Shape_IsValid(shapeId))
				return nullptr;
			return static_cast<Collider2D*>(b2Shape_GetUserData(shapeId));
		}

		bool OwnerHasPlatformTag(Collider2D* collider)
		{
			if (!collider)
				return false;
			Common::IActor* owner = collider->GetOwner();
			return owner && owner->CompareTag(PLATFORM_TAG);
		}

		void PreSolveOneWayPlatform(b2ShapeId shapeIdA, b2ShapeId shapeIdB, b2Manifold* manifold, void* context)
		{
			(void)context;
			if (!manifold)
				return;

			Collider2D* platformCollider = nullptr;
			Collider2D* otherCollider	 = nullptr;

			if (OwnerHasPlatformTag(ColliderFromShape(shapeIdA)))
			{
				platformCollider = ColliderFromShape(shapeIdA);
				otherCollider	 = ColliderFromShape(shapeIdB);
			}
			else if (OwnerHasPlatformTag(ColliderFromShape(shapeIdB)))
			{
				platformCollider = ColliderFromShape(shapeIdB);
				otherCollider	 = ColliderFromShape(shapeIdA);
			}
			else
				return;

			if (!platformCollider || !otherCollider)
				return;

			Common::IActor* otherOwner = otherCollider->GetOwner();
			if (!otherOwner)
				return;

			Rigidbody2D* otherBody = otherOwner->GetComponent<Rigidbody2D>();
			if (!otherBody || !b2Body_IsValid(otherBody->GetBodyID()))
				return;

			if (otherBody->IsDroppingThroughOneWay())
			{
				manifold->pointCount = 0;
				return;
			}

			const b2BodyId dynamicBodyId = otherBody->GetBodyID();
			const b2Vec2	 velocity	  = b2Body_GetLinearVelocity(dynamicBodyId);

			float platformBottom = 0.f;
			float platformTop	 = 0.f;
			platformCollider->GetWorldVerticalBoundsForOneWay(platformBottom, platformTop);

			float otherBottom = 0.f;
			float otherTop	= 0.f;
			otherCollider->GetWorldVerticalBoundsForOneWay(otherBottom, otherTop);

			const float slop = 4.f;

			// Reject when the dynamic body approaches the underside (moving up through the platform).
			if (otherTop < platformTop - slop && velocity.y > 0.f)
				manifold->pointCount = 0;
		}
	} // namespace

	void InstallOneWayPlatformWorldCallback(b2WorldId worldId)
	{
		if (!b2World_IsValid(worldId))
			return;
		b2World_SetPreSolveCallback(worldId, PreSolveOneWayPlatform, nullptr, nullptr);
	}
} // namespace Physics2D
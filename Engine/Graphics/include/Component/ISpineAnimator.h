// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Playback and bone-aim contract for a Spine animator.
/// Game scripts cast to this type so they do not link FoxtrotD3D11.
/// </summary>

#pragma once
#include "FTMath.h"

namespace Graphics
{
	class ISpineAnimator
	{
	public:
		/// @brief Starts or selects animation playback.
		/// @param idx Zero-based element index.
		/// @param isRepeated Whether playback repeats after its final frame.
		virtual void Play(const int idx, bool isRepeated) = 0;

		/// @brief Flips the rendered mesh to face left or right.
		/// @param dir Negative for left, positive for right.
		virtual void SetDirection(int dir) const = 0;

		/// @brief World position of a skeleton bone, in the same space used to draw the animation.
		/// @param boneName Bone name in the loaded skeleton.
		/// @param outPosition Receives the bone origin in world units.
		/// @return True when the bone exists on the loaded animation.
		virtual bool GetBoneWorldPosition(const char* boneName, Math::FTVector3& outPosition) = 0;

		/// @brief Unit right axis of a skeleton bone, in the same space used to draw the animation.
		/// @param boneName Bone name in the loaded skeleton.
		/// @param outDirection Receives the bone's +X direction in world units.
		/// @return True when the bone exists and its right axis has length.
		virtual bool GetBoneWorldRight(const char* boneName, Math::FTVector3& outDirection) = 0;

		/// @brief Rotates driverBone so alignedBone's right axis points at a world position.
		/// @param driverBone Bone whose local rotation is changed.
		/// @param alignedBone Bone whose +X axis is aligned. Must be driverBone or a descendant.
		/// @param worldTarget Point in the same world space used to draw the animation.
		/// @param minRotation Lowest local rotation written to driverBone, in degrees.
		/// @param maxRotation Highest local rotation written to driverBone, in degrees.
		/// @return True when both bones exist, alignedBone hangs off driverBone, and the target is not on the driver pivot.
		virtual bool AimBoneRight(
			const char*			   driverBone,
			const char*			   alignedBone,
			const Math::FTVector3& worldTarget,
			float				   minRotation,
			float				   maxRotation) = 0;

		virtual ~ISpineAnimator() = default;
	};

	namespace ChunkKey
	{
		namespace SpineAnimator
		{
			constexpr const char* LOADED_ANIM = "Loaded Anim";
		}
	} // namespace ChunkKey
} // namespace Graphics

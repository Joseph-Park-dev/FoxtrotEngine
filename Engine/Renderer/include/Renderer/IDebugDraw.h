/*
 * Project: Foxtrot Engine
 * Author: Unattributed
 * Last Updated: 2026-12-29T12:41:25.1231323+09:00
 */
#pragma once

#include "FTMath.h"

namespace Renderer
{
	/// Borrowed from the graphics plugin. Query again after a plugin reload.
	constexpr const char* DEBUG_DRAW_INTERFACE = "DebugDraw";

	class IDebugDraw
	{
	public:
		/// Queue a world-space line for this frame's render passes. RGB values are in [0, 1].
		virtual void DrawLine(const Math::FTVector3& start, const Math::FTVector3& end, const Math::FTVector3& color) = 0;

	protected:
		~IDebugDraw() = default;
	};
} // namespace Renderer

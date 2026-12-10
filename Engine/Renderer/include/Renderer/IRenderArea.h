// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
#pragma once

namespace Renderer
{
	/// @brief Opaque render-region contract; platform backends supply concrete types.
	class IRenderArea
	{
	public:
		virtual ~IRenderArea() = default;
	};
} // namespace Renderer
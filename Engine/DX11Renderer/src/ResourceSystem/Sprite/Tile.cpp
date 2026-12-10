// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
// 
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "ResourceSystem/Sprite/Tile.h"

#include "Renderer/FTRectArea.h"
#include "Debugging/DebugMemAlloc.h"

namespace DX11
{
	/// @brief Initializes tile placement and texture selection.
	/// @note Initializes the :Tile base or delegates to its constructor.
	Tile::Tile()
		: mRectOnScreen(DBG_NEW DX11::FTRectArea(0.0f, 0.0f, 0.0f, 0.0f))
		, mRectOnMap(DBG_NEW DX11::FTRectArea(0.0f, 0.0f, 0.0f, 0.0f))
	{
	}

	/// @brief Releases the resources managed by this instance during destruction.
	Tile::~Tile()
	{
		delete mRectOnScreen;
		delete mRectOnMap;
	}
} // namespace DX11

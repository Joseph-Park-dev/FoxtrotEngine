// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
// 
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// @brief Use DBG_NEW / DBG_MALLOC / DBG_REALLOC / DBG_FREE in Foxtrot engine/game code (not in third_party).
/// @note Placement new (`new (ptr) T`) must stay plain `new`.
/// @note spine-cpp types use spine::SpineObject::operator new — keep plain `new` for spine::*.
/// @note FTDS containers use DBG_* for C-heap backing storage so CRT leak dumps include file/line.

#pragma once
#include <cstdlib>
#include <crtdbg.h>

#define DBG_NEW new (_NORMAL_BLOCK, __FILE__, __LINE__)

#ifdef _DEBUG
#define DBG_MALLOC(size) _malloc_dbg((size), _NORMAL_BLOCK, __FILE__, __LINE__)
#define DBG_REALLOC(ptr, size) _realloc_dbg((ptr), (size), _NORMAL_BLOCK, __FILE__, __LINE__)
#define DBG_FREE(ptr) _free_dbg((ptr), _NORMAL_BLOCK)
#else
#define DBG_MALLOC(size) std::malloc(size)
#define DBG_REALLOC(ptr, size) std::realloc((ptr), (size))
#define DBG_FREE(ptr) std::free(ptr)
#endif

//#ifdef FOXTROT_EDITOR
//#define DBG_NEW new( _NORMAL_BLOCK , __FILE__ , __LINE__ )
//#else
//#define DBG_NEW new
//#endif // DEBUG
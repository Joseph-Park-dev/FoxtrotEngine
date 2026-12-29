// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
// 
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Defines global functions that enqueue the events to the EventManager.
/// </summary>

#pragma once
#include "Plugin/CoreExports.h"

#include "FTMath.h"

namespace Common
{
	class IActor;
}

namespace Core
{
	namespace FTDS
	{
		class String;
	}

	// Object Spawning & Destroying
	/// @brief Creates an actor instance and schedules it for the requested scene or group.
	/// @param actor Actor participating in this operation.
	/// @param pos World position for the new actor.
	/// @return Created instantiate instance or resource.
	CORE_API Common::IActor* Instantiate(Common::IActor* actor, Math::FTVector3 pos);
	/// @brief Creates an actor instance and schedules it for the requested scene or group.
	/// @param premadeName Registered name of the premade resource.
	/// @return Created instantiate instance or resource.
	CORE_API Common::IActor* Instantiate(const char* premadeName);

	/// @brief Creates an actor from the premade pool, growing the pool when no idle instance exists.
	/// @param premadeKey Registered FTPremade resource name.
	/// @note Calls Setup() on each component after the actor is reactivated; implementations should tolerate repeated Setup.
	CORE_API Common::IActor* SpawnPooled(const char* premadeKey);
	/// @brief Creates a pooled actor and sets its world position on acquire.
	/// @param premadeKey Registered FTPremade resource name.
	/// @param pos World position for the spawned actor.
	CORE_API Common::IActor* SpawnPooled(const char* premadeKey, Math::FTVector3 pos);
	/// @brief Returns a pooled actor to the idle pool for its premade key.
	/// @param actor Actor previously obtained from SpawnPooled.
	/// @return True when the actor was released to the pool.
	CORE_API bool ReleasePooled(Common::IActor* actor);

	/// @brief Provides an empty lifecycle or extension hook for this implementation.
	/// @param actor Actor participating in this operation.
	CORE_API void Destroy(Common::IActor* actor);

	/// @brief Returns whether the actor exists and is active (implemented in EngineRuntime).
	CORE_API bool IsActorActive(Common::IActor* actor);
} // namespace Core

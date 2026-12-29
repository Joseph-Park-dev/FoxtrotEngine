// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Premade-keyed actor pools for reuse without repeated allocation.
/// </summary>

#pragma once

#include <cstdint>

#include "Plugin/CoreExports.h"
#include "Utility/SingletonMacro.h"

namespace Math
{
	class FTVector3;
}

namespace Common
{
	class IActor;
}

namespace Common::FTDS
{
	template <typename KEY, typename VALUE>
	class HashMap;
	class String;
} // namespace Common::FTDS

namespace Core
{
	class Actor;
	struct PooledActorEntry;
	struct PremadeActorPool;

	class ObjectPoolManager
	{
		SINGLETON(ObjectPoolManager)

	public:
		/// @brief Obtains a pooled actor for the premade key, creating one when the pool is empty.
		/// @param premadeKey Registered FTPremade resource name.
		/// @return Actor scheduled for scene insertion, or nullptr when the premade is unavailable.
		CORE_API Common::IActor* Spawn(const char* premadeKey);

		/// @brief Obtains a pooled actor and sets its world position before activation.
		/// @param premadeKey Registered FTPremade resource name.
		/// @param pos World position applied on acquire.
		/// @return Actor scheduled for scene insertion, or nullptr when the premade is unavailable.
		CORE_API Common::IActor* Spawn(const char* premadeKey, Math::FTVector3 pos);

		/// @brief Returns a pool-spawned actor to the idle pool for its premade key.
		/// @param actor Actor previously obtained from Spawn on this manager.
		/// @return True when the actor was pooled; false for null, unknown, or non-pooled actors.
		CORE_API bool Release(Common::IActor* actor);

		/// @brief Detaches and deletes all pool-owned actors. Call before the scene deletes remaining actors.
		CORE_API void DestroyAllPooledActors();

	private:
		PremadeActorPool* GetOrCreatePool(const char* premadeKey);
		void			  RegisterPooledActor(Actor* actor, const char* premadeKey);
		Actor*			  CreatePooledInstance(const char* premadeKey);
		void			  ScheduleCreateActor(Common::IActor* actor);

		Common::FTDS::HashMap<Common::FTDS::String, PremadeActorPool*>* mPools;
		Common::FTDS::HashMap<uint64_t, PooledActorEntry*>*				mRegistry;
	};
} // namespace Core
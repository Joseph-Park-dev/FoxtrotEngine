// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Minimal RAII scope guards for deterministic teardown without smart pointers.
/// </summary>

#pragma once

#include <type_traits>
#include <utility>

namespace Common
{
	/// @brief Runs a callable when the guard goes out of scope (move dismisses the callback).
	template <typename Fn>
	class ScopeGuard
	{
	public:
		explicit ScopeGuard(Fn&& fn) noexcept(std::is_nothrow_move_constructible_v<Fn>)
			: mFn(std::forward<Fn>(fn))
			, mActive(true)
		{
		}

		ScopeGuard(ScopeGuard&& other) noexcept(std::is_nothrow_move_constructible_v<Fn>)
			: mFn(std::move(other.mFn))
			, mActive(other.mActive)
		{
			other.mActive = false;
		}

		ScopeGuard(const ScopeGuard&) = delete;
		ScopeGuard& operator=(const ScopeGuard&) = delete;
		ScopeGuard& operator=(ScopeGuard&&) = delete;

		/// @brief Prevents the stored callback from running on destruction.
		void Dismiss() noexcept { mActive = false; }

		~ScopeGuard()
		{
			if (mActive)
				mFn();
		}

	private:
		Fn	  mFn;
		bool mActive;
	};

	template <typename Fn>
	ScopeGuard(Fn&&) -> ScopeGuard<Fn>;

	/// @brief Helper for ScopeGuard creation when CTAD is unavailable on older toolsets.
	template <typename Fn>
	ScopeGuard<Fn> MakeScopeGuard(Fn&& fn)
	{
		return ScopeGuard<Fn>(std::forward<Fn>(fn));
	}
} // namespace Common
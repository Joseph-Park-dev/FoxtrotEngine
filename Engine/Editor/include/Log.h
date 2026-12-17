// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Gameplay logging for the editor Console while playing (see FtDebugLog).
/// </summary>

#pragma once

#include "Foxtrot/Core/CoreApi.h"

#include <cstddef>
#include <cstdio>
#include <type_traits>
#include <typeinfo>
#include <utility>

namespace Editor
{
	/// @brief Formats variadic values into one Console line and sends it through FtDebugLog.
	class Console
	{
	public:
		template <typename... Args>
		static void Log(Args&&... args)
		{
			char		 buffer[1024]{};
			std::size_t	 offset = 0;
			bool		 first  = true;
			((offset = Append(buffer, sizeof(buffer), offset, first, std::forward<Args>(args)), first = false), ...);
			if (offset == 0)
				return;
			FtDebugLog(buffer);
		}

	private:
		Console() = delete;

		template <typename T>
		static std::size_t Append(char* buffer, std::size_t capacity, std::size_t offset, bool first, const T& value)
		{
			if (!buffer || capacity == 0 || offset >= capacity)
				return offset;

			const char* separator = first ? "" : " ";
			int			written	  = 0;

			using Decayed = std::decay_t<T>;
			if constexpr (std::is_same_v<Decayed, const char*> || std::is_same_v<Decayed, char*>)
			{
				const char* text = value ? value : "";
				written			 = std::snprintf(buffer + offset, capacity - offset, "%s%s", separator, text);
			}
			else if constexpr (std::is_same_v<Decayed, bool>)
			{
				written = std::snprintf(buffer + offset, capacity - offset, "%s%s", separator, value ? "true" : "false");
			}
			else if constexpr (std::is_integral_v<Decayed>)
			{
				written = std::snprintf(
					buffer + offset,
					capacity - offset,
					"%s%lld",
					separator,
					static_cast<long long>(value));
			}
			else if constexpr (std::is_floating_point_v<Decayed>)
			{
				written = std::snprintf(
					buffer + offset,
					capacity - offset,
					"%s%.4f",
					separator,
					static_cast<double>(value));
			}
			else
			{
				written = std::snprintf(
					buffer + offset,
					capacity - offset,
					"%s[%s]",
					separator,
					typeid(T).name());
			}

			if (written <= 0)
				return offset;
			const std::size_t next = offset + static_cast<std::size_t>(written);
			return next < capacity ? next : capacity - 1;
		}
	};
} // namespace Editor
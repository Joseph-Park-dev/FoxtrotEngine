// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// Buffers build and gameplay debug lines for the editor Console window.
/// </summary>

#pragma once

#include "FTDS/Static/FTString.h"
#include "FTDS/Dynamic/DynamicArray.h"
#include "Utility/SingletonMacro.h"

namespace Editor
{
	enum class ConsoleLineKind
	{
		Build,
		Debug
	};

	class EditorConsole
	{
		SINGLETON(EditorConsole)

	public:
		/// @brief Clears build lines and resets ingestion state for a new refresh build.
		void BeginBuildCapture();
		/// @brief Appends one build or MSBuild output line.
		/// @param line Single line without a trailing newline.
		void AppendBuildLine(const char* line);
		/// @brief Appends one gameplay debug line from Editor::Log / FtDebugLog.
		/// @param line Single line without a trailing newline.
		void AppendDebugLine(const char* line);
		/// @brief Reads new text from the shared game-build.log file when a refresh is running.
		/// @param buildLogPath Wide path to game-build.log under %TEMP%\\FoxtrotEngine.
		void IngestBuildLogFile(const wchar_t* buildLogPath);
		/// @brief Marks whether a game project MSBuild is in flight.
		void SetBuildInProgress(bool inProgress);
		/// @brief Draws the ImGui Console window.
		/// @param showDebugLines When false, debug lines are hidden (edit mode).
		void Display(bool showDebugLines);
		/// @brief Removes all buffered lines.
		void ClearAll();

	private:
		struct Line
		{
			Common::FTDS::String Text;
			ConsoleLineKind		 Kind;
		};

		void AppendLine(const char* line, ConsoleLineKind kind);
		void TrimIfNeeded();
		void ReleaseAllLines();

		Common::FTDS::DynamicArray<Line*>* mLines;
		uint64_t						   mBuildLogOffset;
		bool							   mBuildInProgress;
		bool							   mScrollToBottom;
	};
} // namespace Editor
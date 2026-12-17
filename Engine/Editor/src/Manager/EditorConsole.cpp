// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2026 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Manager/EditorConsole.h"

#include <Windows.h>
#include <cstdio>
#include <string>

#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>

#include "Debugging/DebugMemAlloc.h"

namespace Editor
{
	static constexpr size_t kMaxConsoleLines = 2048;

	void EditorConsole::ReleaseAllLines()
	{
		if (!mLines)
			return;
		for (size_t i = 0; i < mLines->GetSize(); ++i)
			delete mLines->At(i);
		mLines->Clear();
	}

	void EditorConsole::AppendLine(const char* line, ConsoleLineKind kind)
	{
		if (!line || !mLines)
			return;
		Line* entry = DBG_NEW Line();
		entry->Text.Assign(line);
		entry->Kind = kind;
		mLines->PushBack(entry);
		TrimIfNeeded();
		mScrollToBottom = true;
	}

	void EditorConsole::TrimIfNeeded()
	{
		while (mLines->GetSize() > kMaxConsoleLines)
		{
			delete mLines->At(0);
			mLines->Erase(0);
		}
	}

	void EditorConsole::BeginBuildCapture()
	{
		if (!mLines)
			return;
		for (size_t i = mLines->GetSize(); i > 0;)
		{
			--i;
			if (mLines->At(i)->Kind != ConsoleLineKind::Build)
				continue;
			delete mLines->At(i);
			mLines->Erase(i);
		}
		mBuildLogOffset	 = 0;
		mBuildInProgress = true;
		mScrollToBottom	 = true;
	}

	void EditorConsole::AppendBuildLine(const char* line)
	{
		AppendLine(line, ConsoleLineKind::Build);
	}

	void EditorConsole::AppendDebugLine(const char* line)
	{
		AppendLine(line, ConsoleLineKind::Debug);
	}

	void EditorConsole::SetBuildInProgress(bool inProgress)
	{
		if (mBuildInProgress && !inProgress)
			AppendBuildLine("Game project build finished.");
		mBuildInProgress = inProgress;
	}

	void EditorConsole::IngestBuildLogFile(const wchar_t* buildLogPath)
	{
		if (!buildLogPath || !buildLogPath[0])
			return;

		FILE* file = nullptr;
		if (_wfopen_s(&file, buildLogPath, L"rb") != 0 || !file)
			return;

		if (fseek(file, 0, SEEK_END) != 0)
		{
			fclose(file);
			return;
		}
		const long end = ftell(file);
		if (end < 0)
		{
			fclose(file);
			return;
		}
		if (static_cast<uint64_t>(end) < mBuildLogOffset)
			mBuildLogOffset = 0;
		if (fseek(file, static_cast<long>(mBuildLogOffset), SEEK_SET) != 0)
		{
			fclose(file);
			return;
		}

		std::string chunk;
		chunk.resize(static_cast<size_t>(end - static_cast<long>(mBuildLogOffset)));
		const size_t readBytes = fread(chunk.data(), 1, chunk.size(), file);
		fclose(file);
		mBuildLogOffset += static_cast<uint64_t>(readBytes);
		if (readBytes == 0)
			return;

		size_t lineStart = 0;
		for (size_t i = 0; i < readBytes; ++i)
		{
			if (chunk[i] != '\n' && chunk[i] != '\r')
				continue;
			if (i > lineStart)
			{
				std::string line(chunk.data() + lineStart, i - lineStart);
				if (!line.empty())
					AppendBuildLine(line.c_str());
			}
			while (i + 1 < readBytes && (chunk[i + 1] == '\n' || chunk[i + 1] == '\r'))
				++i;
			lineStart = i + 1;
		}
	}

	void EditorConsole::ClearAll()
	{
		ReleaseAllLines();
		mBuildLogOffset	 = 0;
		mBuildInProgress = false;
		mScrollToBottom	 = true;
	}

	void EditorConsole::Display(bool showDebugLines)
	{
		if (!ImGui::Begin("Console"))
		{
			ImGui::End();
			return;
		}

		if (ImGui::Button("Clear"))
			ClearAll();
		ImGui::SameLine();
		ImGui::TextDisabled("%s", mBuildInProgress ? "Building..." : "Idle");

		const ImGuiWindowFlags childFlags = ImGuiWindowFlags_HorizontalScrollbar;
		if (ImGui::BeginChild("ConsoleScroll", ImVec2(0.f, 0.f), ImGuiChildFlags_Borders, childFlags))
		{
			const size_t count = mLines ? mLines->GetSize() : 0;
			for (size_t i = 0; i < count; ++i)
			{
				const Line* line = mLines->At(i);
				if (!line)
					continue;
				if (line->Kind == ConsoleLineKind::Debug && !showDebugLines)
					continue;
				if (line->Kind == ConsoleLineKind::Build)
					ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(1.f, 0.85f, 0.45f, 1.f));
				else
					ImGui::PushStyleColor(ImGuiCol_Text, ImVec4(0.75f, 0.9f, 1.f, 1.f));
				ImGui::TextUnformatted(line->Text.C_Str());
				ImGui::PopStyleColor();
			}
			if (mScrollToBottom)
				ImGui::SetScrollHereY(1.f);
			mScrollToBottom = false;
		}
		ImGui::EndChild();
		ImGui::End();
	}

	EditorConsole::EditorConsole()
		: mLines(DBG_NEW Common::FTDS::DynamicArray<Line*>(256))
		, mBuildLogOffset(0)
		, mBuildInProgress(false)
		, mScrollToBottom(true)
	{
	}

	EditorConsole::~EditorConsole()
	{
		ReleaseAllLines();
		delete mLines;
		mLines = nullptr;
	}
} // namespace Editor
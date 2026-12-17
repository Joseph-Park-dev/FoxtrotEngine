#include "Renderer/DX11Renderer.h"
#include "ChunkLoader.h"
// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "EditorLayer.h"

#include <Windows.h>
#include <shellapi.h>
#include <cstring>
#include <filesystem>
#include <string>
#include <unordered_map>
#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui/imgui.h>
#include <imgui/backends/imgui_impl_dx11.h>
#include <imgui/backends/imgui_impl_win32.h>
#include <imgui/imgui_internal.h>
#include <ImGuiFileDialog/ImGuiFileDialog.h>
#include <d3d11.h>

#include "Actor/ActorData.h"
#include "EditorElement.h"
#include "ComponentRegistry.h"
#include "CommandHistory.h"
#include "Command.h"
#include "EditorSceneManager.h"
#include "EditorScene.h"
#include "EditorCamera.h"
#include "Manager/EditorShapes.h"
#include "Manager/ResourceManager.h"
#include "ResourceSystem/FTResource.h"

#include "Renderer/IWindow.h"
#include "Renderer/DX11Window.h"
#include "Renderer/FTRectArea.h"
#include "InputSystem/IInputDevice.h"
#include "EditorRenderer.h"
#include "EventSystem/EventFunctions.h"
#include "FileSystem/FileTypes.h"

#include "ResourceSystem/ResPath.h"
#include "EditorFtConfig.h"
#include "Plugin/GetFunc.h"
#include "Manager/AnimationManager.h"
#include "FileSystem/DLLPath.h"

#include "Renderer/ViewportRenderer.h"
#include "Core/FTCore.h"
#include "Manager/PluginManager.h"
#include "Manager/TagManager.h"
#include "FTDS/Static/HashMap.h"
#include "Plugin/IEditorResourceService.h"
#include "Actor/IActor.h"
#include "Foxtrot/Core/CoreApi.h"
#include "Manager/EditorConsole.h"

namespace
{
	void FT_CALL EditorLogSink(const char* message, FtLogChannel channel, void*)
	{
		if (!message || !message[0] || channel != FtLogChannel_Debug)
			return;
		if (!Core::FTCore::GetInstance()->GetIsUpdating())
			return;
		Editor::EditorConsole::GetInstance()->AppendDebugLine(message);
	}
	void RemapEditorActorTagsOnRemove(int removedIndex)
	{
		Editor::EditorScene* scene = Editor::EditorSceneManager::GetInstance()->GetEditorScene();
		if (!scene || !scene->Actors())
			return;

		scene->Actors()->IterateArray([&](Common::IActor* actor) {
			if (!actor)
				return;
			int& tag = actor->GetTagRef();
			if (tag == removedIndex)
				tag = 0;
			else if (removedIndex < tag)
				--tag;
			if (Common::ActorData* data = actor->GetData())
				data->SyncActorGroupFromTag();
		});
	}

	void RemapEditorActorTagsOnSwap(int indexA, int indexB)
	{
		Editor::EditorScene* scene = Editor::EditorSceneManager::GetInstance()->GetEditorScene();
		if (!scene || !scene->Actors())
			return;

		scene->Actors()->IterateArray([&](Common::IActor* actor) {
			if (!actor)
				return;
			int& tag = actor->GetTagRef();
			if (tag == indexA)
				tag = indexB;
			else if (tag == indexB)
				tag = indexA;
			if (Common::ActorData* data = actor->GetData())
				data->SyncActorGroupFromTag();
		});
	}

	void RegisterTagManagerEditorCallbacks()
	{
		static bool registered = false;
		if (registered)
			return;
		registered = true;
		Core::TagManager::SetEditorActorRemapCallbacks(RemapEditorActorTagsOnRemove, RemapEditorActorTagsOnSwap);
	}
} // namespace

namespace Editor
{
	using namespace Core;

	namespace
	{
		constexpr const char* kFileMenuLabels[] = { "New Project", "Open Project", "Save", "Save As", "Open" };
		constexpr size_t	  kFileMenuLabelCount = sizeof(kFileMenuLabels) / sizeof(kFileMenuLabels[0]);
		constexpr float kSceneTransportButtonSize = 28.f;

		enum class SceneTransportGlyph
		{
			Play,
			Pause,
			Stop,
		};

		void DrawSceneTransportGlyph(ImDrawList* draw, const ImRect& bb, SceneTransportGlyph glyph)
		{
			const ImU32 col = ImGui::GetColorU32(ImGuiCol_Text);
			const float pad = 7.f;
			const float h	= bb.Max.y - bb.Min.y;
			const float w	= bb.Max.x - bb.Min.x;

			switch (glyph)
			{
			case SceneTransportGlyph::Play:
			{
				const ImVec2 top(bb.Min.x + pad, bb.Min.y + pad);
				const ImVec2 bottom(bb.Min.x + pad, bb.Max.y - pad);
				const ImVec2 tip(bb.Max.x - pad, bb.Min.y + h * 0.5f);
				draw->AddTriangleFilled(top, bottom, tip, col);
				break;
			}
			case SceneTransportGlyph::Pause:
			{
				const float barW = (w - pad * 3.f) * 0.5f;
				draw->AddRectFilled(
					ImVec2(bb.Min.x + pad, bb.Min.y + pad),
					ImVec2(bb.Min.x + pad + barW, bb.Max.y - pad),
					col);
				draw->AddRectFilled(
					ImVec2(bb.Max.x - pad - barW, bb.Min.y + pad),
					ImVec2(bb.Max.x - pad, bb.Max.y - pad),
					col);
				break;
			}
			case SceneTransportGlyph::Stop:
				draw->AddRectFilled(
					ImVec2(bb.Min.x + pad, bb.Min.y + pad),
					ImVec2(bb.Max.x - pad, bb.Max.y - pad),
					col);
				break;
			}
		}

		void CenterCursorForWidth(float totalWidth)
		{
			const float avail = ImGui::GetContentRegionAvail().x;
			const float off	= (avail - totalWidth) * 0.5f;
			if (off > 0.f)
				ImGui::SetCursorPosX(ImGui::GetCursorPosX() + off);
		}

		bool SceneTransportIconButton(const char* id, SceneTransportGlyph glyph, bool enabled)
		{
			const ImVec2 size(kSceneTransportButtonSize, kSceneTransportButtonSize);
			if (!enabled)
				ImGui::PushStyleVar(ImGuiStyleVar_Alpha, ImGui::GetStyle().Alpha * 0.5f);

			const bool pressed = ImGui::Button(id, size);
			const ImRect bb(ImGui::GetItemRectMin(), ImGui::GetItemRectMax());
			DrawSceneTransportGlyph(ImGui::GetWindowDrawList(), bb, glyph);

			if (!enabled)
			{
				ImGui::PopStyleVar();
				return false;
			}
			return pressed;
		}

		std::string WideToUtf8(LPCWSTR wide)
		{
			if (!wide)
				return {};
			const int bytes = WideCharToMultiByte(CP_UTF8, 0, wide, -1, nullptr, 0, nullptr, nullptr);
			if (bytes <= 1)
				return {};
			std::string utf8(static_cast<size_t>(bytes - 1), '\0');
			WideCharToMultiByte(CP_UTF8, 0, wide, -1, utf8.data(), bytes, nullptr, nullptr);
			return utf8;
		}

		bool TryParseCommandLineProjectPath(std::string& outPath)
		{
			int		argc = 0;
			LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
			if (!argv)
				return false;

			const char* prefix	 = "--project";
			const size_t prefixLen = std::strlen(prefix);
			bool		 found	 = false;
			for (int i = 1; i < argc; ++i)
			{
				const std::string arg = WideToUtf8(argv[i]);
				if (arg.rfind(prefix, 0) != 0)
					continue;

				if (arg.size() == prefixLen && i + 1 < argc)
				{
					outPath = WideToUtf8(argv[i + 1]);
					found	= true;
					break;
				}
				if (prefixLen < arg.size() && arg[prefixLen] == '=')
				{
					outPath = arg.substr(prefixLen + 1);
					found	= true;
					break;
				}
			}

			LocalFree(argv);
			return found && !outPath.empty();
		}
	} // namespace

	/// @brief Initializes the services and state required before this object's runtime lifecycle begins.
	/// @param renderer Renderer providing the graphics device and current render state.
	void EditorLayer::Initialize(Core::IRenderer* renderer)
	{
		RegisterTagManagerEditorCallbacks();
		LoadEditorConfig();
		mProjectGateActive = true;

		mGetProjPathFunc	 = Core::GetFunc<GET_PROJ_PATH_FUNC>(Common::DLLPath::CORE_EDITOR, ProcName::GetProjectPath);
		mGetChunkPathFunc	 = Core::GetFunc<GET_CHUNK_PATH_FUNC>(Common::DLLPath::CORE_EDITOR, ProcName::GetChunkPath);
		mGetAssetPathFunc	 = Core::GetFunc<GET_ASSET_PATH_FUNC>(Common::DLLPath::CORE_EDITOR, ProcName::GetAssetPath);
		mSetChunkIsSavedFunc = Core::GetFunc<SET_CHUNK_IS_SAVED_FUNC>(Common::DLLPath::CORE_EDITOR, ProcName::SetChunkIsSaved);

		RefreshGameBehaviors();

		mRenderer	= renderer;
		mResService = DBG_NEW Common::FTDS::DynamicArray<Core::IEditorResourceService*>;

		auto iterBegin = Core::GetAvailablePlugins()->Begin();
		for (auto iter = iterBegin; iter != Core::GetAvailablePlugins()->End(); ++iter)
		{
			// HashMap iterators visit empty buckets as well as registered plugins.
			if (!*iter || !(*iter)->Value())
				continue;
			void* resService = (*iter)->Value()->QueryInterface(Core::IEditorResourceService::INTERFACE_NAME);
			if (resService)
				mResService->PushBack(static_cast<Core::IEditorResourceService*>(resService));
		}

		std::string commandLineProject;
		if (TryParseCommandLineProjectPath(commandLineProject) && ProjectExists(commandLineProject))
			OpenProject(commandLineProject);

		FtSetLogSink(&EditorLogSink, nullptr);
	}

	/// @brief Fills the editor viewport while the project gate is active.
	void EditorLayer::DisplayProjectGateBackdrop()
	{
		const ImGuiViewport* viewport = ImGui::GetMainViewport();
		ImGui::SetNextWindowPos(viewport->Pos);
		ImGui::SetNextWindowSize(viewport->Size);

		const ImGuiWindowFlags backdropFlags =
			ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings |
			ImGuiWindowFlags_NoNav | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoBringToFrontOnFocus;

		ImGui::PushStyleVar(ImGuiStyleVar_WindowRounding, 0.f);
		ImGui::Begin("##ProjectGateBackdrop", nullptr, backdropFlags);
		ImGui::PopStyleVar();
		ImGui::End();
	}

	/// @brief Hard gate shown until a Foxtrot project directory is active.
	void EditorLayer::DisplayStartupProjectModal()
	{
		const char* windowId = "StartupProject";
		ImVec2		center	= ImGui::GetMainViewport()->GetCenter();
		ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));
		ImGui::SetNextWindowSize(ImVec2(560.f, 400.f), ImGuiCond_FirstUseEver);

		const ImGuiWindowFlags windowFlags =
			ImGuiWindowFlags_NoCollapse | ImGuiWindowFlags_NoDocking | ImGuiWindowFlags_NoSavedSettings;

		if (!ImGui::Begin(windowId, nullptr, windowFlags))
		{
			ImGui::End();
			return;
		}

		ImGui::TextUnformatted("Foxtrot Engine");
		ImGui::Separator();

		const float columnWidth =
			(ImGui::GetContentRegionAvail().x - ImGui::GetStyle().ItemSpacing.x) * 0.5f;
		if (ImGui::Button("New project", ImVec2(columnWidth, 0.f)))
		{
			mFileMenuEvent				 = FileMenuEvents::NewProject;
			mPendingStartupFolderDialog = true;
		}
		ImGui::SameLine();
		if (ImGui::Button("Load project", ImVec2(columnWidth, 0.f)))
		{
			mFileMenuEvent				 = FileMenuEvents::OpenProject;
			mPendingStartupFolderDialog = true;
		}

		ImGui::Spacing();
		ImGui::Separator();
		ImGui::TextUnformatted("Recent projects");

		const ImVec2 recentRegion = ImGui::GetContentRegionAvail();
		if (ImGui::BeginChild("StartupRecentProjects", recentRegion, true))
		{
			Common::FTDS::DynamicArray<Common::FTDS::String>* paths = mRecentProjects.GetPaths();
			size_t												count = paths ? paths->GetSize() : 0;
			const float removeWidth = ImGui::GetFrameHeight();

			for (size_t i = 0; i < count;)
			{
				const char* path = paths->At(i).C_Str();
				if (!EditorRecentProjects::IsStoredPathReadable(path))
				{
					mRecentProjects.RemoveAt(i);
					SaveEditorConfig();
					count = paths->GetSize();
					continue;
				}

				ImGui::PushID(static_cast<int>(i));

				const float pathWidth =
					ImGui::GetContentRegionAvail().x - removeWidth - ImGui::GetStyle().ItemSpacing.x;
				if (ImGui::Button(path, ImVec2(pathWidth, 0.f)))
				{
					std::string selected(path);
					OpenProject(selected);
				}
				ImGui::SameLine(0.f, ImGui::GetStyle().ItemSpacing.x);
				if (ImGui::Button("X", ImVec2(removeWidth, 0.f)))
				{
					mRecentProjects.RemoveAt(i);
					SaveEditorConfig();
					ImGui::PopID();
					count = paths->GetSize();
					continue;
				}

				ImGui::PopID();
				++i;
			}

			if (count == 0)
				ImGui::TextUnformatted("(No recent projects)");
		}
		ImGui::EndChild();

		ImGui::End();
	}

	/// @brief Handles ImGuiFileDialog for file-menu project and chunk actions.
	void EditorLayer::ProcessFileMenuDialogs(const char* const* fileMenu, size_t labelCount)
	{
		if (!fileMenu || labelCount < kFileMenuLabelCount)
			return;

		switch (mFileMenuEvent)
		{
			case FileMenuEvents::None:
				if (!mProjectGateActive)
					ImGuiFileDialog::Instance()->Close();
				break;

			case FileMenuEvents::NewProject:
			{
				if (mPendingStartupFolderDialog)
				{
					IGFD::FileDialogConfig config;
					config.flags = ImGuiFileDialogFlags_Modal;
					ImGuiFileDialog::Instance()->OpenDialog(fileMenu[0], "Choose Directory", nullptr, config);
					mPendingStartupFolderDialog = false;
				}
				if (ImGuiFileDialog::Instance()->Display(fileMenu[0]))
				{
					if (ImGuiFileDialog::Instance()->IsOk())
					{
						std::string path = ImGuiFileDialog::Instance()->GetCurrentPath();
						CreateNewProject(path);
						if (ProjectExists(path))
							OpenProject(path);
					}
					mFileMenuEvent = FileMenuEvents::None;
				}
				break;
			}

			case FileMenuEvents::OpenProject:
			{
				if (mPendingStartupFolderDialog)
				{
					IGFD::FileDialogConfig config;
					config.flags = ImGuiFileDialogFlags_Modal;
					ImGuiFileDialog::Instance()->OpenDialog(fileMenu[1], "Choose Directory", nullptr, config);
					mPendingStartupFolderDialog = false;
				}
				if (ImGuiFileDialog::Instance()->Display(fileMenu[1]))
				{
					if (ImGuiFileDialog::Instance()->IsOk())
					{
						std::string path = ImGuiFileDialog::Instance()->GetCurrentPath();
						OpenProject(path);
					}
					mFileMenuEvent = FileMenuEvents::None;
				}
				break;
			}
			case FileMenuEvents::Save:
			{
				if (ImGuiFileDialog::Instance()->Display(fileMenu[2]))
				{
					if (ImGuiFileDialog::Instance()->IsOk())
					{
						std::string path = ImGuiFileDialog::Instance()->GetFilePathName();
						Save(path);
					}
					mFileMenuEvent = FileMenuEvents::None;
				}
				break;
			}
			case FileMenuEvents::SaveAs:
			{
				if (ImGuiFileDialog::Instance()->Display(fileMenu[3]))
				{
					if (ImGuiFileDialog::Instance()->IsOk())
					{
						std::string path = ImGuiFileDialog::Instance()->GetFilePathName();
						SaveAs(path);
					}
					mFileMenuEvent = FileMenuEvents::None;
				}
				break;
			}
			case FileMenuEvents::Open:
			{
				if (ImGuiFileDialog::Instance()->Display(fileMenu[4]))
				{
					if (ImGuiFileDialog::Instance()->IsOk())
					{
						std::string path = ImGuiFileDialog::Instance()->GetFilePathName();
						Open(path);
					}
					mFileMenuEvent = FileMenuEvents::None;
				}
				break;
			}
			default:
				break;
		}
	}

	/// @brief Advances frame-dependent state using the current time step.
	/// @param deltaTime Elapsed frame time in seconds.
	/// @param editorWin Editor window receiving the UI or rendering output.
	/// @param input Input state for the current frame.
	/// @param renderer Renderer providing the graphics device and current render state.
	/// @param gameCam Camera used to render the game scene.
	/// @param editorCam Camera used for editor navigation.
	void EditorLayer::Update(float deltaTime, Core::IWindow* editorWin, Core::IWindow* gameWin, Core::IInputDevice* input, Core::IRenderer* renderer, Core::ICamera* gameCam, Editor::EditorCamera* editorCam)
	{
		PollGameDllCommand();
		PollGameBuildLog();

		mGameWindow = gameWin;
		if (mPendingGameWindowApply && mGameWindow)
		{
			ApplyGameWindowSettings();
			mPendingGameWindowApply = false;
		}

		mGizmo.BlockWindowMove();
		ImGui_ImplDX11_NewFrame();
		ImGui_ImplWin32_NewFrame();
		ImGui::NewFrame();
		mGizmo.BeginFrame();

		mSaveKeyPressed		 = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey::ImGuiKey_S);
		mSaveAsKeyPressed	 = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey::ImGuiKey_LeftShift | ImGuiKey::ImGuiKey_S);
		mOpenKeyPressed		 = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey::ImGuiKey_O);
		mConfirmKeyPressed	 = ImGui::IsKeyPressed(ImGuiKey::ImGuiKey_Enter);
		mUndoKeyPressed		 = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey::ImGuiKey_Z);
		mRedoKeyPressed		 = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiMod_Shift | ImGuiKey::ImGuiKey_Z);
		mDeleteKeyPressed	 = ImGui::IsKeyPressed(ImGuiKey::ImGuiKey_Delete);
		mDuplicateKeyPressed = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey::ImGuiKey_D);
		mRefreshKeyPressed = ImGui::IsKeyChordPressed(ImGuiMod_Ctrl | ImGuiKey::ImGuiKey_R);

		if (mRefreshKeyPressed)
			RefreshGamePlugin();

		CommandHistory::GetInstance()->Update();

		if (mProjectGateActive)
		{
			DisplayProjectGateBackdrop();
			DisplayStartupProjectModal();
			ProcessFileMenuDialogs(kFileMenuLabels, kFileMenuLabelCount);
			DisplayErrorMessage();
			ImGui::EndFrame();
			mGizmo.BlockWindowMove();
			return;
		}

		ImGui::DockSpaceOverViewport();
		DisplayMainMenuBar();
		DisplayHierarchyMenu();
		DisplayResourceMenu();
		DisplayInspectorMenu();

		ImGui::Begin("Camera Menu");
		editorCam->DisplayGameCameraMenu(gameCam);
		editorCam->DisplayEditorCameraMenu();
		ImGui::End();

		DisplayInfoMessage();
		DisplayErrorMessage();

		DisplayViewport(editorWin, input, renderer, editorCam);
		DisplayFrameRate();
		DisplayConsole();
		ProcessPendingSceneTransport();
		ImGui::EndFrame();
		mGizmo.BlockWindowMove();
	}

	/// @brief Displays the rendered scene texture and handles viewport interaction.
	/// @param editorWin Editor window receiving the UI or rendering output.
	/// @param input Input state for the current frame.
	/// @param renderer Renderer providing the graphics device and current render state.
	void EditorLayer::DisplayViewport(Core::IWindow* editorWin, Core::IInputDevice* input, Core::IRenderer* renderer, EditorCamera* editorCam)
	{
		if (!ImGui::Begin("Scene"))
		{
			mCursorOnViewport = false;
			ImGui::End();
			return;
		}
		DisplaySceneTransportToolbar();
		const ImVec2 content = ImGui::GetContentRegionAvail();
		if (content.x > 0 && content.y > 0)
		{
			const ImVec2 size(static_cast<float>(static_cast<int>(content.x)), static_cast<float>(static_cast<int>(content.y)));
			auto* area = static_cast<DX11::FTRectArea*>(editorWin->GetRenderArea());
			if (size.x >= 1 && size.y >= 1 &&
				(area->GetSize().x != size.x || area->GetSize().y != size.y))
			{
				mViewport->InitializeTexture(static_cast<DX11::DX11Renderer*>(renderer), size.x, size.y);
				area->Set(0.f, 0.f, size.x, size.y);
			}
			ImGui::Image((ImTextureID)(intptr_t)mViewport->GetViewportSRV().Get(), size);
			mCursorOnViewport = ImGui::IsItemHovered();
			const ImVec2 imagePosition = ImGui::GetItemRectMin();
			mGizmo.Manipulate(mFocusedEditorElement, editorCam, imagePosition, size, mCursorOnViewport);
		}
		else
		{
			mCursorOnViewport = false;
		}

		ImGui::End();
	}

	/// @brief Displays current timing and frame-rate information in the editor.
	void EditorLayer::DisplayFrameRate()
	{
		ImGui::Begin("Frame Rate");
		// Display current frame rate
		ImGui::Text("Average %.3f ms/frame (%.1f FPS)", 1000.0f / ImGui::GetIO().Framerate, ImGui::GetIO().Framerate);
		ImGui::End();
	}

	/// @brief Draws the editor Console window (build output and debug logs while playing).
	void EditorLayer::DisplayConsole()
	{
		const bool showDebug = FTCore::GetInstance()->GetIsUpdating();
		Editor::EditorConsole::GetInstance()->Display(showDebug);
	}

	/// @brief Repositions or sizes the current ImGui control to fit the available content region.
	/// @param opened Whether the editor window remains open.
	void EditorLayer::AdjustGUI(bool* opened)
	{
		if (!ImGui::Begin("Editor Configuration", opened))
			ImGui::End();
		else
		{
			ImGuiIO& io = ImGui::GetIO();
			CommandHistory::GetInstance()->UpdateFloatValue("Font Scale", io.FontGlobalScale);

			ImGui::Separator();
			ImGui::Text("Game Window");
			CommandHistory::GetInstance()->UpdateIntValue("Width", mGameWindowWidth, 1, 7680, INTMOD_SPEED);
			CommandHistory::GetInstance()->UpdateIntValue("Height", mGameWindowHeight, 1, 4320, INTMOD_SPEED);
			CommandHistory::GetInstance()->UpdateBoolValue("Show Game Window", mShowGameWindow);

			ImGui::Separator();
			ImGui::Text("Scene Viewport");
			if (ImGui::ColorEdit4(
					"Background",
					mViewportClearColor,
					ImGuiColorEditFlags_Float | ImGuiColorEditFlags_AlphaBar))
				ApplyViewportBackgroundSettings();

			if (ImGui::Button("Apply"))
			{
				ApplyGameWindowSettings();
				ApplyViewportBackgroundSettings();
				SaveEditorConfig();
			}
		}
		ImGui::End();
	}

	/// @brief Builds the editor's top-level menu bar.
	void EditorLayer::DisplayMainMenuBar()
	{
		IGFD::FileDialogConfig config;
		config.flags = ImGuiFileDialogFlags_Modal;
		if (ImGui::BeginMainMenuBar())
		{
			const char* selection = nullptr;
			if (ImGui::Button("File"))
				ImGui::OpenPopup("FilePopUp");

			if (ImGui::BeginPopup("FilePopUp"))
			{
				for (size_t i = 0; i < kFileMenuLabelCount; ++i)
					if (ImGui::Selectable(kFileMenuLabels[i]))
						selection = kFileMenuLabels[i];
				ImGui::EndPopup();
			}

			if (selection == kFileMenuLabels[0])
			{
				ImGuiFileDialog::Instance()->OpenDialog(kFileMenuLabels[0], "Choose Directory", nullptr, config);
				mFileMenuEvent = FileMenuEvents::NewProject;
			}
			else if (selection == kFileMenuLabels[1])
			{
				ImGuiFileDialog::Instance()->OpenDialog(kFileMenuLabels[1], "Choose Directory", nullptr, config);
				mFileMenuEvent = FileMenuEvents::OpenProject;
			}
			else if (selection == kFileMenuLabels[2] || mSaveKeyPressed)
			{
				if (CHUNK_IS_SAVED)
				{
					if (!mGetProjPathFunc()->IsEmpty())
					{
						Editor::ChunkLoader::GetInstance()->SaveChunk(mGetChunkPathFunc()->C_Str());
						printf("Chunk saved to %s", mGetChunkPathFunc()->C_Str());
						mInfoType = InfoType::ChunkIsSaved;
					}
					else
						printf("Saved file path doesn't exist but trying to access it");
				}
				else
				{
					IGFD::FileDialogConfig saveConfig;
					saveConfig.path = mGetProjPathFunc()->C_Str();
					ImGuiFileDialog::Instance()->OpenDialog(kFileMenuLabels[2], "Choose Directory", Common::FileTypes::CHUNK, saveConfig);
					mFileMenuEvent = FileMenuEvents::Save;
				}
			}
			else if (selection == kFileMenuLabels[3] || mSaveAsKeyPressed)
			{
				IGFD::FileDialogConfig saveAsConfig;
				saveAsConfig.path = mGetProjPathFunc()->C_Str();
				ImGuiFileDialog::Instance()->OpenDialog(kFileMenuLabels[3], "Choose Directory", Common::FileTypes::CHUNK, saveAsConfig);
				mFileMenuEvent = FileMenuEvents::SaveAs;
			}
			else if (selection == kFileMenuLabels[4] || mOpenKeyPressed)
			{
				if (!mGetProjPathFunc()->IsEmpty())
				{
					IGFD::FileDialogConfig openConfig;
					openConfig.path = mGetProjPathFunc()->C_Str();
					ImGuiFileDialog::Instance()->OpenDialog(kFileMenuLabels[4], "Choose File", Common::FileTypes::CHUNK, openConfig);
					mFileMenuEvent = FileMenuEvents::Open;
				}
			}

			DisplayEditMenu();
			DisplayManagersMenu();
			DisplayPluginManagerMenu();

			if (ImGui::Button("New Empty Actor"))
				reinterpret_cast<EditorScene*>(EditorSceneManager::GetInstance()->GetCurrentScene())
					->AddEditorElement();

			if (ImGui::Button("Wireframe"))
			{
				// if (mRenderer)
				//{
				//	if (mRenderer->GetFillMode() == DX11::FillMode::SOLID)
				//	{
				//		mRenderer->SetFillMode(DX11::FillMode::WIRE_FRAME);
				//		DX11::ResourceManager::GetResource(DX11::DX11PSO::Type, )
				//	}
				//	else if (renderer->GetFillMode() == FillMode::WireFrame)
				//		renderer->SetFillMode(FillMode::Solid);
				// }
			}
			ImGui::EndMainMenuBar();
		}

		ProcessFileMenuDialogs(kFileMenuLabels, kFileMenuLabelCount);
	}

	/// @brief Builds the editor's edit menu, including command-history actions.
	void EditorLayer::DisplayEditMenu()
	{
		const size_t maxMenuEle			= 1;
		const char*	 menu[maxMenuEle]	= { "Preferences" };
		static bool	 opened[maxMenuEle] = { false };
		if (ImGui::Button("Edit"))
			ImGui::OpenPopup("EditPopUp");

		if (ImGui::BeginPopup("EditPopUp"))
		{
			for (size_t i = 0; i < maxMenuEle; ++i)
				if (ImGui::Selectable(menu[i]))
					opened[i] = menu[i];
			ImGui::EndPopup();
		}

		if (opened[0])
			AdjustGUI(&opened[0]);
	}

	/// @brief Builds editor controls for engine manager state.
	void EditorLayer::DisplayManagersMenu()
	{
		const size_t maxMenuEle			= 5;
		const char*	 menu[maxMenuEle]	= {
			"Animation Manager", "Sound Manager", "Font Manager", "Collision Manager", "Tag Manager" };
		static bool	 opened[maxMenuEle] = { false, false, false, false, false };

		if (ImGui::Button("Managers"))
			ImGui::OpenPopup("ManagerPopUp");

		if (ImGui::BeginPopup("ManagerPopUp"))
		{
			for (size_t i = 0; i < maxMenuEle; ++i)
				if (ImGui::Selectable(menu[i]))
					opened[i] = true;
			ImGui::EndPopup();
		}

		if (opened[0])
			DX11::AnimationManager::GetInstance()->UpdateUI(&opened[0]);
		// if (opened[1])
		//	SoundManager::GetInstance()->UpdateUI(&opened[1]);
		// if (opened[2])
		//	FontManager::GetInstance()->UpdateUI(&opened[2]);
		// if (opened[3])
		//	CollisionManager::GetInstance()->UpdateUI(&opened[3]);
		if (opened[4])
			Core::TagManager::GetInstance()->UpdateUI(&opened[4]);
	}

	/// @brief Draws the scene actor hierarchy and processes selection changes.
	void EditorLayer::DisplayHierarchyMenu()
	{
		std::string menuID = "Hierarchy Menu";
		ImGui::Begin(menuID.c_str());
		if (ImGui::BeginListBox("Hierarchy", ImVec2(-FLT_MIN, ImGui::GetContentRegionMax().y)))
		{
			std::vector<EditorElement*> lowest;
			EditorSceneManager::GetInstance()->GetLowests(lowest);

			if (0 < lowest.size())
			{
				// Display EditorElements as a list of selections.
				size_t idx = 0;
				for (EditorElement* ele : lowest)
				{
					ImGui::PushID(ele->GetID());
					DisplaySelection(ele, idx);
					ImGui::PopID();
				}
			}
			ImGui::EndListBox();

			EditorSceneManager::GetInstance()->GetCurrentScene()->Actors()->IterateArray([&](Core::IActor* actor) {
				EditorElement* ele = static_cast<EditorElement*>(actor);
				ele->SetIsDisplayed(false);
			});
		}

		// if (mDuplicateKeyPressed)
		//	EditorSceneManager::GetInstance()->GetEditorScene()->AddEditorElement(mFocusedEditorElement);
		ImGui::End();
	}

	/// @brief Draws selectable entries and applies the selected value.
	/// @param element Element to insert or edit.
	/// @param index Zero-based element index.
	void EditorLayer::DisplaySelection(EditorElement* element, size_t& index)
	{
		Common::FTDS::String indentedName = Common::FTDS::String(element->GetHierarchyLevel(), '\t');
		indentedName.Append(element->GetName());

		if (ImGui::Selectable(indentedName.C_Str(), mActorNameIdx == index))
		{
			mActorNameIdx = static_cast<int>(index);

			// IntEditCommand* command = DBG_NEW IntEditCommand(mActorNameIdx);
			// command->SetNextVal(mActorNameIdx);
			//  CommandHistory::GetInstance()->AddCommand(command);

			EditorSceneManager::GetInstance()->GetEditorScene()->UnfocusEditorElements();
			mFocusedEditorElement = element;
			mFocusedEditorElement->SetIsFocused(true);
		}

		ProcessDragEvent(element);
		ProcessDropEvent(element);
		++index;

		// Recurse to display child Actors in the list.
		if (0 < element->GetChildActors()->GetSize())
		{
			Common::FTDS::DynamicArray<IActor*>* childActors = element->GetChildActors();
			for (auto child = childActors->Begin(); child != childActors->End(); ++child)
			{
				EditorElement* childElem = static_cast<EditorElement*>(*child);
				DisplaySelection(childElem, index);
			}
		}
	}

	/// @brief Handles editor drag interactions for the selected object.
	/// @param from Source container whose values are copied.
	void EditorLayer::ProcessDragEvent(EditorElement* from)
	{
		if (ImGui::BeginDragDropSource())
		{
			mDraggedEditorElement = static_cast<void*>(from);
			ImGui::SetDragDropPayload("DND_DEMO_CELL", mDraggedEditorElement, sizeof(EditorElement*));
			ImGui::EndDragDropSource();
		}
	}

	/// @brief Handles an item dropped onto the editor target.
	/// @param target Target object or value sought by the operation.
	void EditorLayer::ProcessDropEvent(EditorElement* target)
	{
		// Assign the actor as a child to an another.
		if (ImGui::BeginDragDropTarget())
		{
			if (const ImGuiPayload* payload = ImGui::AcceptDragDropPayload("DND_DEMO_CELL"))
			{
				IM_ASSERT(payload->DataSize == sizeof(EditorElement*));
				EditorElement* child = static_cast<EditorElement*>(mDraggedEditorElement);
				if (child->GetParent() == target)
				{
					target->RemoveChild(child);
					if (target->GetParent())
						target->GetParent()->AddChild(child);
					child->SetHierarchyLevel(target->GetHierarchyLevel());
					SetHierarchyLvRecurse(child, -1);
				}
				else
				{
					if (child->GetParent())
					{
						Common::FTDS::DynamicArray<IActor*>* children = child->GetParent()->GetChildActors();

						int pos = children->Find(child);
						if (pos != -1)
							children->Erase(pos);
						child->SetParent(nullptr);
					}
					target->AddChild(child);
					child->SetHierarchyLevel(target->GetHierarchyLevel() + 1);
					SetHierarchyLvRecurse(child, 1);

					//// Move "child" actor to the back of its parent.
					// elements.erase(elements.begin() + payload_n);

					//// iter = the location of parent element.
					// auto iter = std::find(elements.begin(), elements.end(), target);
					//++iter;
					// elements.insert(iter, child);

					// iter		  = std::find(elements.begin(), elements.end(), target);
					// size_t offset = iter - elements.begin();
					//// Iterate over the children of "child" Actor.
					// for (size_t i = 0; i < child->GetChildActors().size(); ++i)
					//{
					//	EditorElement* subChild = static_cast<EditorElement*>(child->GetChildActors().at(i));
					//	subChild->SetHierarchyLevel(child->GetHierarchyLevel() + 1);

					//	// Find the location of subChild in the vector.
					//	auto subIter = std::find(elements.begin(), elements.end(), subChild);
					//	elements.erase(subIter);

					//	// Insert the subChild at the back of "child"
					//	elements.insert(elements.begin() + offset, subChild);
					//}
				}
			}
			ImGui::EndDragDropTarget();
		}
	}

	/// @brief Updates the hierarchy lv recurse used by subsequent operations.
	/// @param element Element to insert or edit.
	/// @param val Value to assign, insert, or process.
	void EditorLayer::SetHierarchyLvRecurse(EditorElement* element, int val)
	{
		Common::FTDS::DynamicArray<Core::IActor*>* childActors = element->GetChildActors();
		if (childActors->GetSize() < 1)
			return;

		for (auto child = childActors->Begin(); child != childActors->End(); ++child)
		{
			EditorElement* subChild = static_cast<EditorElement*>(*child);
			subChild->SetHierarchyLevel(subChild->GetHierarchyLevel() + val);
			SetHierarchyLvRecurse(subChild, val);
		}
	}

	/// @brief Draws the editor's resource management panel.
	void EditorLayer::DisplayResourceMenu()
	{
		std::string menuID = "Resource Manager";
		ImGui::Begin(menuID.c_str());

		for (auto iter = mResService->Begin(); iter != mResService->End(); ++iter)
			(*iter)->DisplayLoadedResources();

		ImGui::End();
	}

	/// @brief Draws editable properties for the currently selected editor element.
	void EditorLayer::DisplayInspectorMenu()
	{
		std::string menuID = "Inspector";
		ImGui::Begin(menuID.c_str());
		EditorScene* scene = EditorSceneManager::GetInstance()->GetEditorScene();
		if (0 < scene->GetActors()->GetSize())
		{
			if (mFocusedEditorElement)
			{
				mFocusedEditorElement->UpdateUI(false);
				if (mDeleteKeyPressed)
				{
					// Delete game object, and erase the pointed from std::vector
					int actorPos = scene->Actors()->Find(mFocusedEditorElement);
					scene->Actors()->Erase(actorPos);

					delete mFocusedEditorElement;
					mFocusedEditorElement = nullptr;

					if (0 < mActorNameIdx)
						mActorNameIdx = static_cast<int>(scene->Actors()->GetSize()) - 1;
				}
			}
		}
		// ResizeUIWindow(menuID);
		ImGui::End();
	}

	/// @brief Updates dependent camera and rendering state after the scene viewport is resized.
	/// @param size Number of elements or bytes required by the operation.
	/// @return True if the operation succeeds or the tested condition holds; otherwise false.
	bool EditorLayer::SceneViewportSizeChanged(ImVec2 size)
	{
		return size != ImGui::GetContentRegionAvail();
	}

	/// @brief Tests whether the required project files or directory are present.
	/// @param projDir Project directory.
	/// @return True when the required project files or directory are present; otherwise false.
	bool EditorLayer::ProjectExists(std::string projDir)
	{
		return EditorRecentProjects::IsValidFoxtrotProject(projDir.c_str());
	}

	/// @brief Displays an informational message through the platform's message UI.
	void EditorLayer::DisplayInfoMessage()
	{
		switch (mInfoType)
		{
			case InfoType::ChunkIsSaved:
				PopUpInfo(".chunk is saved.");
				break;
			case InfoType::PremadeIsCreated:
			{
				auto onConfirm = [this]()
					-> void {
					Common::FTDS::String name = mFocusedEditorElement->GetName();
					name.Append(Common::FileTypes::PREMADE);

					Common::FTDS::String* assetPath = mGetAssetPathFunc ? mGetAssetPathFunc() : nullptr;
					if (!assetPath)
						return;

					Common::FTDS::String filePath;
					filePath.Assign(*assetPath);
					filePath.Append(name);

					using CreatePremadeFn = void* (*)(const char*, const char*, Common::IActor*);
					CreatePremadeFn createPremade = Core::GetFunc<CreatePremadeFn>(
						Common::DLLPath::CORE_EDITOR,
						"CreatePremade");
					if (createPremade)
						createPremade(name.C_Str(), filePath.C_Str(), mFocusedEditorElement);
					ImGui::CloseCurrentPopup();
					mInfoType = InfoType::None;
				};
				if (mFocusedEditorElement)
				{
					Common::FTDS::String msg;
					msg.Assign("Create Premade with name : ");
					msg.Append(mFocusedEditorElement->GetName().C_Str());
					msg.Append("?");
					PopUpInfo("Create Premade", msg.C_Str(), onConfirm);
				}
			}
			break;
			default:
				break;
		}
	}

	/// @brief Displays an error message through the platform's message UI.
	void EditorLayer::DisplayErrorMessage()
	{
		switch (mErrorType)
		{
			case ErrorType::None:
				break;

			case ErrorType::ProjectPathExists:
				PopUpError(
					"Project path exists",
					"Foxtrot Engine project\nalready exists in this directory.");
				break;

			case ErrorType::ProjectNotValid:
				PopUpError(
					"Project Not Valid",
					"The directory is not a valid Foxtrot Engine Project");
				break;

			case ErrorType::ProjectPathNotEmpty:
				PopUpError(
					"Folder Not Empty",
					"The directory is not empty to create a FT Engine Project.");
				break;

			case ErrorType::ChunkNotSaved:
			{
				std::function<void()> onConfirm = [this]()
					-> void {
					SaveEditorConfig();
					FTCore::GetInstance()->SetIsRunning(false);
					mErrorType = ErrorType::None;
					ImGui::CloseCurrentPopup();
				};

				std::function<void()> onCancel = [this]()
					-> void {
					mErrorType = ErrorType::None;
					ImGui::CloseCurrentPopup();
				};

				PopUpInquiry(
					"Chunk is not saved",
					".Chunk is not saved.\n Discard the chunk?",
					onConfirm,
					onCancel);
			}
			break;

			default:
				break;
		}
	}

	/// @brief Shows an informational popup.
	/// @param msg Windows message containing input or window data.
	void EditorLayer::PopUpInfo(const char* msg)
	{
		ImGui::OpenPopup("Info");
		// Always center this window when appearing
		ImVec2 center = ImGui::GetMainViewport()->GetCenter();
		ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

		if (ImGui::BeginPopupModal("Info", NULL))
		{
			ImGui::TextUnformatted(msg);
			ImGui::Separator();
			ImGui::SetItemDefaultFocus();

			if (ImGui::Button("OK", ImVec2(120, 0)))
			{
				ImGui::CloseCurrentPopup();
				mInfoType = InfoType::None;
			}
			ImGui::EndPopup();
		}
	}

	/// @brief Shows an error popup and returns its user response when applicable.
	/// @param title Window title or dialog caption.
	/// @param msg Windows message containing input or window data.
	void EditorLayer::PopUpError(const char* title, const char* msg)
	{
		ImGui::OpenPopup(title);
		// Always center this window when appearing
		ImVec2 center = ImGui::GetMainViewport()->GetCenter();
		ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

		if (ImGui::BeginPopupModal(title, NULL))
		{
			ImGui::TextUnformatted(msg);
			ImGui::Separator();

			if (ImGui::Button("OK", ImVec2(120, 0)))
			{
				ImGui::CloseCurrentPopup();
				mErrorType = ErrorType::None;
			}
			ImGui::SetItemDefaultFocus();
			ImGui::EndPopup();
		}
	}

	/// @brief Initializes the directories and configuration for a new editor project.
	/// @param path Filesystem path of the resource or project.
	void EditorLayer::CreateNewProject(std::string& path)
	{
		bool projExists	 = ProjectExists(path.c_str());
		bool pathIsEmpty = std::filesystem::is_empty(path);

		if (!projExists && pathIsEmpty)
		{
			mGetProjPathFunc()->Assign(path.c_str());

			Common::FTDS::String assetDir(*mGetProjPathFunc());
			Common::FTDS::String buildDir(*mGetProjPathFunc());
			Common::FTDS::String chunkDir(*mGetProjPathFunc());
			Common::FTDS::String engineDir(*mGetProjPathFunc());
			Common::FTDS::String gameDataDir("");

			assetDir.Append("\\Assets");
			buildDir.Append("\\Builds");
			chunkDir.Append("\\Chunks");
			engineDir.Append("\\FoxtrotEngine");
			gameDataDir.Assign(engineDir.C_Str(), "\\GameData", Common::FileTypes::GDPACK);

			std::filesystem::create_directory(assetDir.C_Str());
			std::filesystem::create_directory(buildDir.C_Str());
			std::filesystem::create_directory(chunkDir.C_Str());
			std::filesystem::create_directory(engineDir.C_Str());

			std::ofstream ofs(engineDir.C_Str());
			Common::FileIOHelper::BeginDataPackSave(ofs, ChunkKey::GAME_DATA);
			Common::FileIOHelper::BeginDataPackSave(ofs, ChunkKey::CHUNK_LIST);
			Common::FileIOHelper::EndDataPackSave(ofs, ChunkKey::CHUNK_LIST);
			Common::FileIOHelper::EndDataPackSave(ofs, ChunkKey::GAME_DATA);
			Common::FileIOHelper::SaveBufferToFile(ofs);
		}
		else
		{
			if (projExists)
				mErrorType = ErrorType::ProjectPathExists;
			else if (!pathIsEmpty)
				mErrorType = ErrorType::ProjectPathNotEmpty;
		}
	}

	/// @brief Resolves the open project's Game.dll (Builds first, then Plugins).
	bool EditorLayer::ResolveProjectGameDllPath(Common::FTDS::String& path) const
	{
		path.Assign("");
		if (!mGetProjPathFunc || !mGetProjPathFunc() || mGetProjPathFunc()->IsEmpty())
			return false;

		std::error_code error;
		const std::filesystem::path root(mGetProjPathFunc()->C_Str());
		const std::filesystem::path editorGame = "Builds" / std::filesystem::path("x64") / "Foxtrot_Editor_Debug" / "Game.dll";
		const std::filesystem::path candidates[] = {
			root / editorGame,
			root / "FoxtrotEngine" / editorGame,
			root / ".." / "FoxtrotEngine" / editorGame,
		};
		for (const std::filesystem::path& builds : candidates)
		{
			if (std::filesystem::exists(builds, error))
			{
				path.Assign(builds.string().c_str());
				return true;
			}
			error.clear();
		}

		const std::filesystem::path plugins = root / "Plugins" / "Game.dll";
		if (std::filesystem::exists(plugins, error))
		{
			path.Assign(plugins.string().c_str());
			return true;
		}

		return false;
	}

	// Freed in ShutDown. A function-local std::wstring keeps a debug-heap proxy until Editor.dll unloads.
	std::wstring* gAttemptedGameDll = nullptr;

	/// @brief Maps the open project's Game.dll when it is not the loaded module, then refreshes component factories.
	void EditorLayer::RefreshGameBehaviors()
	{
		Common::FTDS::String gamePath;
		if (ResolveProjectGameDllPath(gamePath))
		{
			std::error_code		  error;
			std::filesystem::path projectDll(gamePath.C_Str());
			bool				  matches = false;
			if (HMODULE game = GetModuleHandleA("Game.dll"))
			{
				wchar_t loaded[32768]{};
				if (GetModuleFileNameW(game, loaded, 32768))
					matches = std::filesystem::equivalent(projectDll, loaded, error) && !error;
			}

			const std::wstring key = projectDll.wstring();
			if (!matches && (!gAttemptedGameDll || *gAttemptedGameDll != key))
			{
				if (!gAttemptedGameDll)
					gAttemptedGameDll = DBG_NEW std::wstring();
				*gAttemptedGameDll = key;
				if (auto* plugins = Core::GetAvailablePlugins())
				{
					for (auto it = plugins->Begin(); it != plugins->End(); ++it)
					{
						if (!*it || !(*it)->Value() || !(*it)->Key().Equal("Game"))
							continue;
						(*it)->Value()->ClearRegisteredComponents();
						break;
					}
				}
				SuspendComponentRenderingForModule("Game");
				ReloadPluginModuleFromFile("Game", projectDll.wstring().c_str());
			}
			else if (matches)
			{
				delete gAttemptedGameDll;
				gAttemptedGameDll = nullptr;
			}
		}

		ComponentRegistry::GetInstance()->FetchFromImportedDLLs();
	}

	/// @brief Caches the .vcxproj path from the project root.
	/// @param projectRoot Absolute path of the opened project directory.
	void EditorLayer::CacheVisualStudioProject(const char* projectRoot)
	{
		mVisualStudioProject.Assign("");
		if (!projectRoot || !projectRoot[0])
			return;

		std::error_code				error;
		const std::filesystem::path root(projectRoot);
		if (!std::filesystem::is_directory(root, error) || error)
			return;

		std::filesystem::path chosen;
		try
		{
			for (const std::filesystem::directory_entry& entry : std::filesystem::directory_iterator(root))
			{
				if (!entry.is_regular_file())
					continue;
				if (_wcsicmp(entry.path().extension().c_str(), L".vcxproj") != 0)
					continue;
				if (chosen.empty() || entry.path().filename().wstring() < chosen.filename().wstring())
					chosen = entry.path();
			}
		}
		catch (const std::filesystem::filesystem_error&)
		{
			return;
		}

		if (!chosen.empty())
			mVisualStudioProject.Assign(chosen.string().c_str());
	}

	/// @brief Loads the selected editor project and its configured paths.
	/// @param path Filesystem path of the resource or project.
	void EditorLayer::OpenProject(std::string& path)
	{
		if (ProjectExists(path))
		{
			EditorSceneManager::GetInstance()->GetEditorScene()->DeleteAll();
			EditorShapes::GetInstance()->DeleteAll();
			// ResourceManager::GetInstance()->DeleteAll();
			DirectoryHelper::GetInstance()->SetProjectPath(path.c_str());
			mRecentProjects.Record(path.c_str());
			mProjectGateActive = false;
			SaveEditorConfig();
			CacheVisualStudioProject(path.c_str());
			RefreshGameBehaviors();
			// Reload can free the module that owned a previously queried service.
			RefreshAfterPluginLoad();

			// CSV, JSON, and text have to be loaded before graphics resources that reference them.
			Common::FTDS::String* assetPath = PATH_ASSET;
			const char*			  assets	= (assetPath && assetPath->C_Str()) ? assetPath->C_Str() : nullptr;
			Core::IEditorResourceService* coreService = nullptr;
			if (auto* plugins = Core::GetAvailablePlugins())
			{
				for (auto it = plugins->Begin(); it != plugins->End(); ++it)
				{
					if (!*it || !(*it)->Value() || !(*it)->Key().Equal("Core"))
						continue;
					coreService = static_cast<Core::IEditorResourceService*>(
						(*it)->Value()->QueryInterface(Core::IEditorResourceService::INTERFACE_NAME));
					break;
				}
			}
			if (coreService && assets)
				coreService->LoadAllResourcesInAsset(assets, mRenderer);

			if (mResService && assets)
			{
				const size_t serviceCount = mResService->GetSize();
				for (size_t i = 0; i < serviceCount; ++i)
				{
					Core::IEditorResourceService* service = mResService->At(i);
					if (!service || service == coreService)
						continue;
					service->LoadDefaultResources(assets, mRenderer);
					service->LoadAllResourcesInAsset(assets, mRenderer);
				}
			}
		}
		else
			mErrorType = ErrorType::ProjectNotValid;
	}

	/// @brief Writes the current editor document to its configured path.
	/// @param path Filesystem path of the resource or project.
	void EditorLayer::Save(std::string& path)
	{
		mGetChunkPathFunc()->Assign(path.c_str());
		Editor::ChunkLoader::GetInstance()->SaveChunk(mGetChunkPathFunc()->C_Str());
		mInfoType = InfoType::ChunkIsSaved;
		mSetChunkIsSavedFunc(true);
	}

	/// @brief Selects a destination and writes the current editor document there.
	/// @param path Filesystem path of the resource or project.
	void EditorLayer::SaveAs(std::string& path)
	{
		mGetChunkPathFunc()->Assign(path.c_str());
		Editor::ChunkLoader::GetInstance()->SaveChunk(mGetChunkPathFunc()->C_Str());
		mInfoType = InfoType::ChunkIsSaved;
		mSetChunkIsSavedFunc(true);
	}

	/// @brief Clears the open scene and loads the current .chunk again.
	/// @return True when a chunk path was loaded.
	bool EditorLayer::ReloadCurrentChunk()
	{
		if (!mGetChunkPathFunc || !mGetChunkPathFunc() || mGetChunkPathFunc()->IsEmpty())
			return false;

		mFocusedEditorElement = nullptr;
		if (mInPlaySession)
		{
			Editor::ChunkLoader::GetInstance()->DeleteCopiedChunk();
			FTCore::GetInstance()->SetIsUpdating(false);
			mInPlaySession = false;
		}
		DX11::DebugShapes::GetInstance()->DeleteAll();
		EditorShapes::GetInstance()->DeleteAll();
		if (EditorScene* scene = EditorSceneManager::GetInstance()->GetEditorScene())
			scene->DeleteAll();
		Editor::ChunkLoader::GetInstance()->LoadChunk(mGetChunkPathFunc()->C_Str());
		if (mSetChunkIsSavedFunc)
			mSetChunkIsSavedFunc(true);
		printf("Reloaded chunk %s\n", mGetChunkPathFunc()->C_Str());
		return true;
	}

	void EditorLayer::StartScenePlay()
	{
		if (mInPlaySession)
			return;
		if (!CHUNK_IS_SAVED)
		{
			printf("Chunk file must be saved before playing");
			return;
		}
		if (!mGetChunkPathFunc || mGetChunkPathFunc()->IsEmpty())
		{
			printf("Saved file path doesn't exist but trying to access it");
			return;
		}

		EditorScene* scene = EditorSceneManager::GetInstance()->GetEditorScene();
		if (!scene)
			return;

		mFocusedEditorElement = nullptr;
		Editor::ChunkLoader::GetInstance()->SaveChunk(mGetChunkPathFunc()->C_Str());
		DX11::DebugShapes::GetInstance()->DeleteAll();
		EditorShapes::GetInstance()->DeleteAll();
		scene->DeleteAll();

		Common::FTDS::String copiedPath = {};
		Editor::ChunkLoader::GetInstance()->CopyChunk(copiedPath, mGetChunkPathFunc()->C_Str());
		Editor::ChunkLoader::GetInstance()->LoadChunk(copiedPath.C_Str());

		mInPlaySession = true;
		FTCore::GetInstance()->SetIsUpdating(true);
	}

	void EditorLayer::StopScenePlay()
	{
		if (!mInPlaySession)
			return;
		if (!CHUNK_IS_SAVED)
			return;
		if (!mGetChunkPathFunc || mGetChunkPathFunc()->IsEmpty())
			return;

		Editor::ChunkLoader::GetInstance()->DeleteCopiedChunk();

		EditorScene* scene = EditorSceneManager::GetInstance()->GetEditorScene();
		if (!scene)
			return;

		mFocusedEditorElement = nullptr;
		FTCore::GetInstance()->SetIsUpdating(false);
		DX11::DebugShapes::GetInstance()->DeleteAll();
		EditorShapes::GetInstance()->DeleteAll();
		scene->DeleteAll();

		Editor::ChunkLoader::GetInstance()->LoadChunk(mGetChunkPathFunc()->C_Str());
		mInPlaySession = false;
	}

	void EditorLayer::ToggleScenePause()
	{
		if (!mInPlaySession)
			return;

		FTCore::GetInstance()->SetIsUpdating(!FTCore::GetInstance()->GetIsUpdating());
	}

	void EditorLayer::DisplaySceneTransportToolbar()
	{
		const bool inPlay		= mInPlaySession;
		const bool playEnabled	= !inPlay;
		const bool pauseEnabled = inPlay;
		const bool stopEnabled	= inPlay;

		const ImGuiStyle& style	  = ImGui::GetStyle();
		const float		  spacing = style.ItemSpacing.x;
		const float		  rowWidth =
			kSceneTransportButtonSize * 3.f + spacing * 2.f;

		CenterCursorForWidth(rowWidth);

		if (SceneTransportIconButton("##ScenePlay", SceneTransportGlyph::Play, playEnabled) && playEnabled)
			mPendingSceneTransport = SceneTransportRequest::Play;
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("Play");

		ImGui::SameLine();
		if (SceneTransportIconButton("##ScenePause", SceneTransportGlyph::Pause, pauseEnabled) && pauseEnabled)
			mPendingSceneTransport = SceneTransportRequest::Pause;
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("Pause");

		ImGui::SameLine();
		if (SceneTransportIconButton("##SceneStop", SceneTransportGlyph::Stop, stopEnabled) && stopEnabled)
			mPendingSceneTransport = SceneTransportRequest::Stop;
		if (ImGui::IsItemHovered(ImGuiHoveredFlags_AllowWhenDisabled))
			ImGui::SetTooltip("Stop");
	}

	void EditorLayer::ProcessPendingSceneTransport()
	{
		switch (mPendingSceneTransport)
		{
		case SceneTransportRequest::None:
			return;
		case SceneTransportRequest::Play:
			StartScenePlay();
			break;
		case SceneTransportRequest::Pause:
			ToggleScenePause();
			break;
		case SceneTransportRequest::Stop:
			StopScenePlay();
			break;
		}
		mPendingSceneTransport = SceneTransportRequest::None;
	}

	/// @brief Opens the selected file or project for subsequent editing.
	/// @param path Filesystem path of the resource or project.
	void EditorLayer::Open(std::string& path)
	{
		mFocusedEditorElement = nullptr;
		EditorSceneManager::GetInstance()->GetEditorScene()->DeleteAll();
		mGetChunkPathFunc()->Assign(path.c_str());
		Editor::ChunkLoader::GetInstance()->LoadChunk(mGetChunkPathFunc()->C_Str());
		// LightManager::GetInstance()->Reset(FTCoreEditor::GetInstance()->GetGameRenderer());
		mSetChunkIsSavedFunc(true);
	}

	/// @brief Persists editor preferences to the configuration file.
	void EditorLayer::SaveEditorConfig()
	{
		if (!Common::FileIOHelper::IsSaveStackClear())
			Common::FileIOHelper::ReleaseSaveBuffers();

		ImGuiIO&	  io = ImGui::GetIO();
		std::ofstream ofs(EditorFtConfig::FILE_PATH);
		mRecentProjects.WritePack(ofs);
		// One pack per flush: SaveBufferToFile writes the buffer in reverse, so two packs
		// must not share a single buffer or section order and headers are wrong on disk.
		Common::FileIOHelper::SaveBufferToFile(ofs);

		Common::FileIOHelper::BeginDataPackSave(ofs, ConfigKey::GUI);
		Common::FileIOHelper::SaveFloat(ofs, ConfigKey::FONT_SCALE, io.FontGlobalScale);
		Common::FileIOHelper::SaveInt(ofs, ConfigKey::GAME_WINDOW_WIDTH, mGameWindowWidth);
		Common::FileIOHelper::SaveInt(ofs, ConfigKey::GAME_WINDOW_HEIGHT, mGameWindowHeight);
		Common::FileIOHelper::SaveBool(ofs, ConfigKey::SHOW_GAME_WINDOW, mShowGameWindow);
		Common::FileIOHelper::SaveFloat(ofs, ConfigKey::VIEWPORT_CLEAR_COLOR_R, mViewportClearColor[0]);
		Common::FileIOHelper::SaveFloat(ofs, ConfigKey::VIEWPORT_CLEAR_COLOR_G, mViewportClearColor[1]);
		Common::FileIOHelper::SaveFloat(ofs, ConfigKey::VIEWPORT_CLEAR_COLOR_B, mViewportClearColor[2]);
		Common::FileIOHelper::SaveFloat(ofs, ConfigKey::VIEWPORT_CLEAR_COLOR_A, mViewportClearColor[3]);
		Common::FileIOHelper::EndDataPackSave(ofs, ConfigKey::GUI);
		Common::FileIOHelper::SaveBufferToFile(ofs);
	}

	/// @brief Restores editor preferences from the configuration file.
	void EditorLayer::LoadEditorConfig()
	{
		ImGuiIO&	  io = ImGui::GetIO();
		std::ifstream ifs(EditorFtConfig::FILE_PATH);
		if (!ifs.good())
		{
			SaveEditorConfig();
			return;
		}

		const Common::FileIOHelper::BufferedLoadScope loadScope(ifs);
		mRecentProjects.ReadPack(ifs);
		Common::FileIOHelper::BeginDataPackLoad(ifs, ConfigKey::GUI);
		Common::FileIOHelper::LoadFloat(ifs, ConfigKey::FONT_SCALE, io.FontGlobalScale);
		Common::FileIOHelper::LoadInt(ifs, ConfigKey::GAME_WINDOW_WIDTH, mGameWindowWidth);
		Common::FileIOHelper::LoadInt(ifs, ConfigKey::GAME_WINDOW_HEIGHT, mGameWindowHeight);
		Common::FileIOHelper::LoadBool(ifs, ConfigKey::SHOW_GAME_WINDOW, mShowGameWindow);
		Common::FileIOHelper::LoadFloat(ifs, ConfigKey::VIEWPORT_CLEAR_COLOR_R, mViewportClearColor[0]);
		Common::FileIOHelper::LoadFloat(ifs, ConfigKey::VIEWPORT_CLEAR_COLOR_G, mViewportClearColor[1]);
		Common::FileIOHelper::LoadFloat(ifs, ConfigKey::VIEWPORT_CLEAR_COLOR_B, mViewportClearColor[2]);
		Common::FileIOHelper::LoadFloat(ifs, ConfigKey::VIEWPORT_CLEAR_COLOR_A, mViewportClearColor[3]);
		mPendingGameWindowApply = true;
		ApplyViewportBackgroundSettings();

		mRecentProjects.ImportLegacyStandalone();
	}

	void EditorLayer::SetViewportRenderer(DX11::ViewportRenderer* viewport)
	{
		mViewport = viewport;
		ApplyViewportBackgroundSettings();
	}

	void EditorLayer::ApplyViewportBackgroundSettings()
	{
		if (!mViewport)
			return;
		mViewport->SetClearColor(mViewportClearColor);
	}

	/// @brief Applies game window size and visibility from editor preferences.
	void EditorLayer::ApplyGameWindowSettings()
	{
		if (!mGameWindow || !mRenderer)
			return;

		if (mGameWindowWidth < 1)
			mGameWindowWidth = 1;
		if (mGameWindowHeight < 1)
			mGameWindowHeight = 1;

		auto* gameWin = static_cast<DX11::DX11Window*>(mGameWindow);
		HWND  hwnd	  = gameWin->GetHandle();
		if (!hwnd)
			return;

		ShowWindow(hwnd, mShowGameWindow ? SW_SHOW : SW_HIDE);

		const DWORD style = static_cast<DWORD>(GetWindowLong(hwnd, GWL_STYLE));
		RECT		rect{ 0, 0, mGameWindowWidth, mGameWindowHeight };
		AdjustWindowRect(&rect, style, FALSE);
		SetWindowPos(
			hwnd,
			nullptr,
			0,
			0,
			rect.right - rect.left,
			rect.bottom - rect.top,
			SWP_NOMOVE | SWP_NOZORDER | SWP_FRAMECHANGED);

		gameWin->SetWidth(static_cast<unsigned int>(mGameWindowWidth));
		gameWin->SetHeight(static_cast<unsigned int>(mGameWindowHeight));
		if (DX11::FTRectArea* area = static_cast<DX11::FTRectArea*>(gameWin->GetRenderArea()))
			area->Set(0.f, 0.f, static_cast<float>(mGameWindowWidth), static_cast<float>(mGameWindowHeight), 0.f);
		gameWin->ResizeWindow(mRenderer);
	}

	/// @brief Submits this object's graphics work for the current frame.
	void EditorLayer::Render()
	{
		ImGui::Render();
		ImGui_ImplDX11_RenderDrawData(ImGui::GetDrawData());
	}

	/// @brief Releases runtime services and resources during engine shutdown.
	void EditorLayer::ShutDown()
	{
		FtSetLogSink(nullptr, nullptr);
		ReleaseEditorPlugins();
		Common::FileIOHelper::ReleaseAllBufferedLoads();
		Common::FileIOHelper::ReleaseSaveBuffers();
		if (ImGui::GetCurrentContext())
			SaveEditorConfig();
		delete gAttemptedGameDll;
		gAttemptedGameDll = nullptr;

		EditorConsole::GetInstance()->Destroy();

		if (ImGuiFileDialog::HasInstance())
		{
			ImGuiFileDialog::Instance()->ReleaseShutdownCaches();
			ImGuiFileDialog::Instance()->Close();
			ImGuiFileDialog::DestroyInstance();
		}
		if (!ImGui::GetCurrentContext())
			return;

		ImGui_ImplDX11_Shutdown();
		ImGui_ImplWin32_Shutdown();
		if (ImFontAtlas* atlas = ImGui::GetIO().Fonts)
			atlas->Clear();
		ImGui::DestroyContext();
	}

	/// @brief Tests whether the cursor lies inside the scene viewport bounds.
	/// @return True when the cursor lies inside the scene viewport bounds; otherwise false.
	bool EditorLayer::CursorOnViewport() const
	{
		return mCursorOnViewport;
	}

	/// @brief Initializes the editor panels and their visibility state.
	/// @note Initializes the :EditorLayer base or delegates to its constructor.
	EditorLayer::EditorLayer()
		: mActorNameIdx(0)
		, mSaveKeyPressed(false)
		, mSaveAsKeyPressed(false)
		, mOpenKeyPressed(false)
		, mUndoKeyPressed(false)
		, mRedoKeyPressed(false)
		, mConfirmKeyPressed(false)
		, mDeleteKeyPressed(false)
		, mDuplicateKeyPressed(false)
		, mRefreshKeyPressed(false)
		, mIsResizingViewport(false)
		, mCursorOnViewport(false)
		, mInPlaySession(false)
		, mPendingSceneTransport(SceneTransportRequest::None)
		, mFocusedEditorElement(nullptr)
		, mDraggedEditorElement(nullptr)
		, mInfoType(InfoType::None)
		, mFileMenuEvent(FileMenuEvents::None)
		, mProjectGateActive(true)
		, mPendingStartupFolderDialog(false)
		, mPluginManagerOpen(false)
		, mGameDllCommandPathsReady(false)
		, mPluginStatus()
		, mVisualStudioProject()
		, mEditorPlugins(DBG_NEW Common::FTDS::DynamicArray<EditorPluginModule*>(8))
		, mViewport(nullptr)
		, mGameWindow(nullptr)
		, mGameWindowWidth(1920)
		, mGameWindowHeight(1080)
		, mShowGameWindow(true)
		, mPendingGameWindowApply(false)
		, mViewportClearColor{ 0.2f, 0.2f, 0.2f, 0.2f }
		, mErrorType(ErrorType::None)
		, mSetChunkIsSavedFunc(nullptr)
		, mGetProjPathFunc(nullptr)
		, mGetChunkPathFunc(nullptr)
		, mGetAssetPathFunc(nullptr)
		, mRenderer(nullptr)
		, mResService(nullptr)
	{
	}

	/// @brief Completes destruction through the object's inheritance hierarchy.
	EditorLayer::~EditorLayer()
	{
		// IGFD singleton is a function-local static; caches are cleared in ShutDown() before ImGui teardown.
		ReleaseEditorPlugins();
		delete mEditorPlugins;
		delete mResService;
	}
} // namespace Editor

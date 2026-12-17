// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------
/// <summary>
/// A singleton object which is responsible of UIs in Foxtrot Editor.
/// All Imgui UIs' Update & Render operations are processed here.
/// </summary>

#pragma once

#include <functional>
#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui.h>
#include <imgui_internal.h>
#include <ImGuiFileDialog/ImGuiFileDialog.h>

#include "Utility/SingletonMacro.h"
#include "Manager/DirectoryHelper.h"
#include "EditorElement.h"
#include "EditorGizmo.h"
#include "CommandHistory.h"
#include "Plugin/IEditorResourceService.h"
#include "EditorRecentProjects.h"

namespace Renderer
{
	class IWindow;
	class IRenderer;
	class ICamera;
}

namespace InputSystem
{
	class IInputDevice;
}

namespace DX11
{
	class DX11Window;
	class DX11InputDevice;
	class ViewportRenderer;
} // namespace DX11

namespace Editor
{
	enum class ErrorType
	{
		None,
		ProjectPathExists,
		ProjectPathNotEmpty,
		ChunkNotSaved,
		ProjectNotValid
	};

	enum class InfoType
	{
		None,
		ChunkIsSaved,
		PremadeIsCreated
	};

	enum class FileMenuEvents
	{
		None,
		NewProject,
		OpenProject,
		Save,
		SaveAs,
		Open
	};

	enum class SceneTransportRequest
	{
		None,
		Play,
		Pause,
		Stop,
	};

	class Command;
	class EditorCamera;
	struct EditorPluginModule;
	class EditorLayer
	{
		SINGLETON(EditorLayer)
	public:
		/// @brief Initializes the services and state required before this object's runtime lifecycle begins.
		/// @param renderer Renderer providing the graphics device and current render state.
		void Initialize(Renderer::IRenderer* renderer);
		/// @brief Updates the viewport renderer used by subsequent operations.
		/// @param viewport Replacement viewport renderer.
		void SetViewportRenderer(DX11::ViewportRenderer* viewport);
		/// @brief Advances frame-dependent state using the current time step.
		/// @param deltaTime Elapsed frame time in seconds.
		/// @param editorWin Editor window receiving the UI or rendering output.
		/// @param input Input state for the current frame.
		/// @param renderer Renderer providing the graphics device and current render state.
		/// @param gameCam Camera used to render the game scene.
		/// @param editorCam Camera used for editor navigation.
		void Update(
			float deltaTime,
			Renderer::IWindow* editorWin,
			Renderer::IWindow* gameWin,
			InputSystem::IInputDevice* input,
			Renderer::IRenderer* renderer,
			Renderer::ICamera* gameCam,
			Editor::EditorCamera* editorCam);
		/// @brief Submits this object's graphics work for the current frame.
		void Render();
		/// @brief Releases runtime services and resources during engine shutdown.
		void ShutDown();

	public:
		/// @brief Exposes the editor element currently selected for inspection.
		/// @return Borrowed access to the focused editor element.
		EditorElement* FocusedEditorElement() { return mFocusedEditorElement; }
		/// @brief Returns the actor name idx used by this editor layer.
		/// @return Borrowed access to the actor name idx.
		/// @note Changes through the returned reference affect this object's stored state.
		int&		   GetActorNameIdx() { return mActorNameIdx; }
		/// @brief Returns the undo key pressed used by this editor layer.
		/// @return Current value of the undo key pressed flag.
		bool		   GetUndoKeyPressed() const { return mUndoKeyPressed; }
		/// @brief Returns the redo key pressed used by this editor layer.
		/// @return Current value of the redo key pressed flag.
		bool		   GetRedoKeyPressed() const { return mRedoKeyPressed; }
		/// @brief Returns the confirm key pressed used by this editor layer.
		/// @return Current value of the confirm key pressed flag.
		bool		   GetConfirmKeyPressed() const { return mConfirmKeyPressed; }
		/// @brief Returns the error type used by this editor layer.
		/// @return Current error type.
		ErrorType	   GetErrorType() const { return mErrorType; }

		Common::FTDS::DynamicArray<Core::IEditorResourceService*>* GetResService() { return mResService; }

		// ImGuiFileDialogFlags& GetFileSelectFlag() { return mFileSelectFlag; }

		/// @brief Updates the info type used by subsequent operations.
		/// @param type Replacement info type.
		void SetInfoType(InfoType type) { mInfoType = type; }
		/// @brief Updates the error type used by subsequent operations.
		/// @param type Replacement error type.
		void SetErrorType(ErrorType type) { mErrorType = type; }

		// Is the cursor on the viewport area?
		/// @brief Tests whether the cursor lies inside the scene viewport bounds.
		/// @return True when the cursor lies inside the scene viewport bounds; otherwise false.
		bool CursorOnViewport() const;

		/// @brief Maps the open project's Game.dll when it is not the loaded module, then refreshes component factories.
		void RefreshGameBehaviors();

	public:
		// Pops up a message box with confirm button only.
		/// @brief Shows an informational popup.
		/// @param title Window title or dialog caption.
		/// @param msg Windows message containing input or window data.
		/// @param onConfirm Callback invoked when the operation is confirmed.
		template <class FUNCTOR>
		void PopUpInfo(const char* title, const char* msg, FUNCTOR&& onConfirm)
		{
			ImGui::OpenPopup(title);
			// Always center this window when appearing
			ImVec2 center = ImGui::GetMainViewport()->GetCenter();
			ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

			if (ImGui::BeginPopupModal(title, NULL))
			{
				ImGui::TextUnformatted(msg);
				ImGui::Separator();
				ImGui::SetItemDefaultFocus();

				if (ImGui::Button("Confirm", ImVec2(120, 0)))
				{
					onConfirm();
					ImGui::CloseCurrentPopup();
					mInfoType = InfoType::None;
				}
				if (ImGui::Button("Cancel", ImVec2(120, 0)))
				{
					ImGui::CloseCurrentPopup();
					mInfoType = InfoType::None;
				}
				ImGui::EndPopup();
			}
		}

		// Pops up a message box with confirm and cancel buttons.
		// (User needs to choose)
		/// @brief Shows a confirmation popup and reports the user's choice.
		/// @param title Window title or dialog caption.
		/// @param msg Windows message containing input or window data.
		/// @param onConfirm Callback invoked when the operation is confirmed.
		/// @param onCancel Callback invoked when the operation is cancelled.
		template <class FUNCTOR>
		void PopUpInquiry(const char* title, const char* msg, FUNCTOR&& onConfirm, FUNCTOR&& onCancel)
		{
			ImGui::OpenPopup(title);
			// Always center this window when appearing
			ImVec2 center = ImGui::GetMainViewport()->GetCenter();
			ImGui::SetNextWindowPos(center, ImGuiCond_Appearing, ImVec2(0.5f, 0.5f));

			if (ImGui::BeginPopupModal(title, NULL))
			{
				ImGui::TextUnformatted(msg);
				ImGui::Separator();
				ImGui::SetItemDefaultFocus();

				if (ImGui::Button("Confirm", ImVec2(120, 0)))
					onConfirm();

				if (ImGui::Button("Cancel", ImVec2(120, 0)))
					onCancel();
				ImGui::EndPopup();
			}
		}

	private:
		Core::GET_PROJ_PATH_FUNC	  mGetProjPathFunc;
		Core::GET_CHUNK_PATH_FUNC	  mGetChunkPathFunc;
		Core::GET_ASSET_PATH_FUNC	  mGetAssetPathFunc;
		Core::SET_CHUNK_IS_SAVED_FUNC mSetChunkIsSavedFunc;

		int mActorNameIdx;

		bool mSaveKeyPressed;
		bool mSaveAsKeyPressed;
		bool mOpenKeyPressed;
		bool mConfirmKeyPressed;

		bool mUndoKeyPressed;
		bool mRedoKeyPressed;
		bool mDeleteKeyPressed;
		bool mDuplicateKeyPressed;
		bool mRefreshKeyPressed;

		// Copy+Paste related
		EditorElement* mFocusedEditorElement;
		void*		   mDraggedEditorElement;

		// Viewport related
		bool		mIsResizingViewport;
		bool		mCursorOnViewport;
		bool		mInPlaySession;
		SceneTransportRequest mPendingSceneTransport;
		EditorGizmo mGizmo;

		// UI event types
		InfoType	   mInfoType;
		ErrorType	   mErrorType;
		FileMenuEvents mFileMenuEvent;
		bool		   mProjectGateActive;
		bool		   mPendingStartupFolderDialog;
		EditorRecentProjects mRecentProjects;
		bool		   mPluginManagerOpen;
		Common::FTDS::String mPluginStatus;
		bool				 mGameDllCommandPathsReady;
		wchar_t				 mGameDllCommandDir[MAX_PATH]{};
		wchar_t				 mGameDllRequestPath[MAX_PATH]{};
		wchar_t				 mGameDllAckTmpPath[MAX_PATH]{};
		wchar_t				 mGameDllAckPath[MAX_PATH]{};
		/// @brief Absolute path of the .vcxproj in the opened project root.
		Common::FTDS::String mVisualStudioProject;
		Common::FTDS::DynamicArray<EditorPluginModule*>* mEditorPlugins;

		DX11::ViewportRenderer* mViewport;

		Renderer::IWindow* mGameWindow;
		int				   mGameWindowWidth;
		int				   mGameWindowHeight;
		bool			   mShowGameWindow;
		bool			   mPendingGameWindowApply;
		float			   mViewportClearColor[4];

		Core::IRenderer*										   mRenderer;
		Common::FTDS::DynamicArray<Core::IEditorResourceService*>* mResService;

	private:
		/// <summary>
		//  Renders viewport.
		//  This is execptionally placed in Update() due to its requirement
		//  to be nested in ImGUi's Frame.
		/// @brief Displays the rendered scene texture and handles viewport interaction.
		/// @param editorWin Editor window receiving the UI or rendering output.
		/// @param input Input state for the current frame.
		/// @param renderer Renderer providing the graphics device and current render state.
		void DisplayViewport(
			Renderer::IWindow*		   editorWin,
			InputSystem::IInputDevice* input,
			Renderer::IRenderer*	   renderer,
			Editor::EditorCamera*	   editorCam);

		// Displays current frame rate.
		/// @brief Displays current timing and frame-rate information in the editor.
		void DisplayFrameRate();

		/// @brief Repositions or sizes the current ImGui control to fit the available content region.
		/// Change the GUI values such as font size.
		/// @param opened Whether the editor window remains open.
		void AdjustGUI(bool* opened);

		// Displays menu docked at the top of the screen
		// & calls the related functions.
		/// @brief Builds the editor's top-level menu bar.
		void DisplayMainMenuBar();
		/// @brief Fills the editor viewport while the project gate is active.
		void DisplayProjectGateBackdrop();
		/// @brief Hard gate shown until a Foxtrot project directory is active.
		void DisplayStartupProjectModal();
		/// @brief Handles ImGuiFileDialog for file-menu project and chunk actions.
		void ProcessFileMenuDialogs(const char* const* fileMenuLabels, size_t labelCount);

		/// @brief Builds the editor's edit menu, including command-history actions.
		/// Displays Edit menu for project-wise settings.
		void DisplayEditMenu();

		// Displays menu docked at the top of the screen
		// & calls the related functions.
		/// @brief Builds editor controls for engine manager state.
		void DisplayManagersMenu();

		/// @brief Resolves the open project's Game.dll (Builds first, then Plugins).
		/// @param path Receives an absolute path when a file exists.
		/// @return True when path was filled.
		bool ResolveProjectGameDllPath(Common::FTDS::String& path) const;

		void RefreshGamePlugin();
		/// @brief Ingests MSBuild output from the last game refresh into the Console window.
		void PollGameBuildLog();
		/// @brief Draws the editor Console window (build output and debug logs while playing).
		void DisplayConsole();
		/// @brief Opens the plugin manager and lists available and loaded plugin DLLs.
		void DisplayPluginManagerMenu();
		/// @brief Loads every plugin DLL in the project directory, reloading ones already imported.
		void ReimportAllPlugins();
		/// @brief Unloads one plugin DLL and loads it again.
		/// @param moduleName Plugin or module name shown in the loaded list.
		/// @return True when the plugin is attached after the reload.
		bool HotReloadPlugin(const char* moduleName);
		/// @brief Stops draw calls for components whose code lives in a module about to be unmapped.
		/// @param moduleName Plugin or module name shown in the loaded list.
		void SuspendComponentRenderingForModule(const char* moduleName);
		/// @brief Unloads one plugin DLL and leaves it unmapped.
		/// @param moduleName Plugin or module name shown in the loaded list.
		/// @return True when the plugin DLL was released.
		bool UnloadPlugin(const char* moduleName);
		/// @brief Unloads or reloads Game.dll when a build script writes a request file.
		void PollGameDllCommand();
		/// @brief Fills cached temp paths for game-dll.req polling (once per editor session).
		/// @return True when request/ack paths are usable.
		bool EnsureGameDllCommandPaths();
		/// @brief Clears the open scene and loads the current .chunk again.
		/// @return True when a chunk path was loaded.
		bool ReloadCurrentChunk();
		/// @brief Starts play mode using a temporary copy of the saved chunk.
		void StartScenePlay();
		/// @brief Ends play mode and reloads the saved chunk.
		void StopScenePlay();
		/// @brief Toggles simulation while remaining in play mode.
		void ToggleScenePause();
		/// @brief Draws centered Play / Pause / Stop controls at the top of the Scene window.
		void DisplaySceneTransportToolbar();
		/// @brief Runs play / pause / stop after ImGui has closed the Scene window for the frame.
		void ProcessPendingSceneTransport();
		/// @brief Unloads plugin DLLs imported by the editor.
		void ReleaseEditorPlugins();
		/// @brief Appends plugin DLL paths found directly in the project directory.
		/// @param paths Receives owned path strings. The caller deletes each entry.
		void CollectPluginDlls(Common::FTDS::DynamicArray<Common::FTDS::String*>& paths) const;
		/// @brief Loads one plugin DLL that the executable has not already loaded.
		/// @param path Filesystem path of the DLL.
		/// @return True when the plugin was attached.
		bool LoadPluginFile(const char* path);
		/// @brief Unloads one plugin DLL previously loaded by the editor.
		/// @param moduleName Plugin or module name.
		/// @return True when an editor-owned plugin of that name was released.
		bool UnloadOwnedPlugin(const char* moduleName);
		/// @brief Tests whether the editor loaded this plugin DLL.
		/// @param moduleName Plugin or module name.
		/// @return True when the editor owns the loaded module.
		bool OwnsPlugin(const char* moduleName) const;
		/// @brief Resolves a plugin name to a DLL path in the project directory.
		/// @param moduleName Plugin or module name.
		/// @param path Receives the matching DLL path.
		/// @return True when a matching DLL is present.
		bool FindPluginFile(const char* moduleName, Common::FTDS::String& path) const;
		/// @brief Refreshes component factories and editor services after a plugin load.
		void RefreshAfterPluginLoad();

		// Displays list of EditorElements in the Scene.
		// & calls the related functions.
		/// @brief Draws the scene actor hierarchy and processes selection changes.
		void DisplayHierarchyMenu();

		// Displays a single selection in the hierarchy.
		/// @brief Draws selectable entries and applies the selected value.
		/// @param actor Actor participating in this operation.
		/// @param index Zero-based element index.
		void DisplaySelection(EditorElement* actor, size_t& index);

		/// @brief Handles editor drag interactions for the selected object.
		/// @param from Source container whose values are copied.
		void ProcessDragEvent(EditorElement* from);
		/// @brief Handles an item dropped onto the editor target.
		/// @param target Target object or value sought by the operation.
		void ProcessDropEvent(EditorElement* target);

		// Recurse through the children of an element, add "val"
		// to the hierarchy levels.
		/// @brief Updates the hierarchy lv recurse used by subsequent operations.
		/// @param element Element to insert or edit.
		/// @param val Value to assign, insert, or process.
		void SetHierarchyLvRecurse(EditorElement* element, int val);

		// Displays FTResources loaded to current project.
		// & calls the related functions.
		/// @brief Draws the editor's resource management panel.
		void DisplayResourceMenu();

		// Displays the focused EditorElement's info.
		// & calls the related functions.
		/// @brief Draws editable properties for the currently selected editor element.
		void DisplayInspectorMenu();

		// Viewport size is changed by dragging.
		/// @brief Updates dependent camera and rendering state after the scene viewport is resized.
		/// @param size Number of elements or bytes required by the operation.
		/// @return True if the operation succeeds or the tested condition holds; otherwise false.
		bool SceneViewportSizeChanged(ImVec2 size);

		// Does Foxtrot Project exists in projDir?
		// std::string is used exceptionally because of readability issue.
		/// @brief Tests whether the required project files or directory are present.
		/// @param projDir Project directory.
		/// @return True when the required project files or directory are present; otherwise false.
		bool ProjectExists(std::string projDir);

		/// @brief Displays an informational message through the platform's message UI.
		void DisplayInfoMessage();
		/// @brief Shows an informational popup.
		/// @param msg Windows message containing input or window data.
		void PopUpInfo(const char* msg);

		/// @brief Displays an error message through the platform's message UI.
		void DisplayErrorMessage();
		/// @brief Shows an error popup and returns its user response when applicable.
		/// @param title Window title or dialog caption.
		/// @param msg Windows message containing input or window data.
		void PopUpError(const char* title, const char* msg);

		// Called according to FileMenuEvents.
		/// @brief Initializes the directories and configuration for a new editor project.
		/// @param path Filesystem path of the resource or project.
		void CreateNewProject(std::string& path);
		/// @brief Loads the selected editor project and its configured paths.
		/// @param path Filesystem path of the resource or project.
		void OpenProject(std::string& path);
		/// @brief Caches the .vcxproj path from the project root.
		/// @param projectRoot Absolute path of the opened project directory.
		void CacheVisualStudioProject(const char* projectRoot);
		/// @brief Writes the current editor document to its configured path.
		/// @param path Filesystem path of the resource or project.
		void Save(std::string& path);
		/// @brief Selects a destination and writes the current editor document there.
		/// @param path Filesystem path of the resource or project.
		void SaveAs(std::string& path);
		/// @brief Opens the selected file or project for subsequent editing.
		/// @param path Filesystem path of the resource or project.
		void Open(std::string& path);

	private:
		/// @brief Persists editor preferences to the configuration file.
		void SaveEditorConfig();
		/// @brief Restores editor preferences from the configuration file.
		void LoadEditorConfig();
		/// @brief Applies game window size and visibility from editor preferences.
		void ApplyGameWindowSettings();
		/// @brief Pushes the editor viewport background clear color to the viewport renderer.
		void ApplyViewportBackgroundSettings();
	};

	namespace ConfigKey
	{
		constexpr const char* GUI			   = "GUI Config";
		constexpr const char* FONT_SCALE	   = "Font Scale";
		constexpr const char* GAME_WINDOW_WIDTH  = "Game Window Width";
		constexpr const char* GAME_WINDOW_HEIGHT = "Game Window Height";
		constexpr const char* SHOW_GAME_WINDOW		 = "Show Game Window";
		constexpr const char* VIEWPORT_CLEAR_COLOR_R = "Viewport Clear Color R";
		constexpr const char* VIEWPORT_CLEAR_COLOR_G = "Viewport Clear Color G";
		constexpr const char* VIEWPORT_CLEAR_COLOR_B = "Viewport Clear Color B";
		constexpr const char* VIEWPORT_CLEAR_COLOR_A = "Viewport Clear Color A";
	} // namespace ConfigKey
} // namespace Editor

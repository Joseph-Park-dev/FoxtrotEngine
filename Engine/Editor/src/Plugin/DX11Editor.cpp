/*
 * Project: Foxtrot Engine
 * Author: Unattributed
 * Last Updated: 2026-12-29T12:45:58.5077934+09:00
 */
#include <cstring>
#include "Manager/EditorShapes.h"
#include "Manager/EditorEventManager.h"
#include <stdexcept>
#include "Renderer/Camera.h"
#include "Foxtrot/Runtime/PlatformApi.h"
#include "EditorScene.h"
#include <stdexcept>
#include "ChunkLoader.h"
// ----------------------------------------------------------------
// Foxtrot Engine 2D
// Copyright (C) 2025 JungBae Park. All rights reserved.
//
// Released under the GNU General Public License v3.0
// See LICENSE in root directory for full details.
// ----------------------------------------------------------------

#include "Plugin/IPlugin.h"

#define IMGUI_DEFINE_MATH_OPERATORS
#include <imgui/imgui.h>
#include <imgui/backends/imgui_impl_dx11.h>
#include <imgui/backends/imgui_impl_win32.h>
#include <Windows.h>
#include <iostream>

#include "EditorLayer.h"
#include "ComponentRegistry.h"
#include "EditorSceneManager.h"
#include "Manager/DirectoryHelper.h"
#include "Manager/PluginManager.h"
#include "EventSystem/EventFunctions.h"
#include "EditorCamera.h"
#include "Manager/ResourceManager.h"
#include "EditorUtils.h"

#include "Debugging/DebugFuncs.h"
#include "Renderer/DX11Window.h"
#include "Renderer/DX11Renderer.h"
#include "Renderer/ViewportRenderer.h"
#include "Renderer/FTRectArea.h"
#include "InputSystem/DX11InputDevice.h"
// EngineRuntime also has Plugin/PluginKey.h; pull DX11 renderer export typedefs explicitly.
#include "../../../DX11Renderer/include/Plugin/PluginKey.h"
#include "FileSystem/DLLPath.h"
#include "FileSystem/GraphicsPluginId.h"
#include "Plugin/GetFunc.h"

#include "Factory/IGraphicsFactory.h"
#include "Factory/IInputSysFactory.h"

#include "Core/FTCore.h"
#include "Plugin/CoreEditorResourceService.h"
#include "Actor/IActor.h"
#include "Component/IComponent.h"

/// @brief Forwards native window messages to the ImGui Win32 backend.
/// @param hWnd Native window receiving the message.
/// @param msg Windows message containing input or window data.
/// @param wParam Message-specific Windows parameter.
/// @param lParam Message-specific Windows parameter.
/// @return Forwards native window messages to the ImGui Win32 backend.
extern IMGUI_IMPL_API LRESULT ImGui_ImplWin32_WndProcHandler(HWND hWnd, UINT msg, WPARAM wParam, LPARAM lParam);
using namespace Editor;

/// @brief Dispatches native window messages for input and window lifecycle handling.
/// @param hwnd Native window receiving the message.
/// @param msg Windows message containing input or window data.
/// @param wParam Message-specific Windows parameter.
/// @param lParam Message-specific Windows parameter.
/// @return Dispatches native window messages for input and window lifecycle handling.
LRESULT CALLBACK WinProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
/// @brief Dispatches native window messages to the game window's input and lifecycle handlers.
/// @param hwnd Native window receiving the message.
/// @param msg Windows message containing input or window data.
/// @param wParam Message-specific Windows parameter.
/// @param lParam Message-specific Windows parameter.
/// @return Dispatches native window messages to the game window's input and lifecycle handlers.
LRESULT CALLBACK GameWinProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);

/// @brief Processes a monitor encountered during display enumeration.
/// @param hMonitor Monitor handle supplied by display enumeration.
/// @param hdcMonitor Monitor device context supplied by enumeration.
/// @param lprcMonitor Monitor bounds supplied by enumeration.
/// @param dwData Caller context supplied to monitor enumeration.
/// @return Processes a monitor encountered during display enumeration.
BOOL CALLBACK MonitorEnumProc(HMONITOR hMonitor, HDC hdcMonitor, LPRECT lprcMonitor, LPARAM dwData)
{
	MONITORINFOEX mi;
	mi.cbSize = sizeof(mi);
	if (GetMonitorInfo(hMonitor, &mi))
	{
		if (!(mi.dwFlags & MONITORINFOF_PRIMARY))
		{
			// This is a secondary monitor
			std::wcout << L"Secondary monitor: " << mi.szDevice << std::endl;
			// Save hMonitor somewhere if needed
			*(HMONITOR*)dwData = hMonitor;
			return FALSE; // stop after finding one
		}
	}
	return TRUE; // continue enumeration
}

namespace
{
	/// @brief Moves the editor HWND onto the target monitor and maximizes within the work area.
	void MaximizeEditorOnMonitor(HWND hwnd, HMONITOR monitor)
	{
		if (!hwnd || !monitor)
			return;

		MONITORINFO mi{};
		mi.cbSize = sizeof(mi);
		if (!GetMonitorInfo(monitor, &mi))
			return;

		SetWindowPos(
			hwnd,
			nullptr,
			mi.rcWork.left,
			mi.rcWork.top,
			0,
			0,
			SWP_NOSIZE | SWP_NOZORDER | SWP_NOACTIVATE);
		ShowWindow(hwnd, SW_MAXIMIZE);
	}

	/// @brief Aligns DX11 backbuffer and ImGui display size with the native client area.
	void SyncEditorWindowClientSize(DX11::DX11Window* window, DX11::DX11Renderer* renderer)
	{
		if (!window || !renderer)
			return;

		HWND hwnd = window->GetHandle();
		RECT client{};
		if (!GetClientRect(hwnd, &client))
			return;

		const unsigned int width  = static_cast<unsigned int>(client.right - client.left);
		const unsigned int height = static_cast<unsigned int>(client.bottom - client.top);
		if (width == 0 || height == 0)
			return;

		if (width != window->GetWidth() || height != window->GetHeight())
		{
			window->SetWidth(width);
			window->SetHeight(height);
			window->ResizeWindow(renderer);
		}

		if (ImGuiContext* ctx = ImGui::GetCurrentContext())
		{
			ImGuiIO& io = ImGui::GetIO();
			io.DisplaySize = ImVec2(static_cast<float>(width), static_cast<float>(height));
		}
	}
} // namespace

#ifdef FOXTROT_EDITOR
namespace Editor
{
	static ICommandHistory* sCommandHistory = nullptr;

	/// @brief Resolves GetCMDHistory from Editor.dll. Safe to call more than once.
	void AcquireCommandHistory()
	{
		if (sCommandHistory != nullptr)
			return;

		sCommandHistory = Core::GetFunc<GET_CMD_HISTORY>(
			Common::DLLPath::EDITOR,
			Core::ProcNames::CMDHistory)();
	}

	/// @brief Returns the command history stored by AcquireCommandHistory.
	/// @return Borrowed command history. Null until AcquireCommandHistory has run.
	ICommandHistory* GetCommandHistory()
	{
		if (!sCommandHistory)
			AcquireCommandHistory();
		return sCommandHistory;
	}
} // namespace Editor
#endif

namespace
{
	/// @brief Disables interactive resizing on the game preview window.
	void DisableGameWindowResize(HWND hwnd)
	{
		if (!hwnd)
			return;

		DWORD style = static_cast<DWORD>(GetWindowLong(hwnd, GWL_STYLE));
		style &= ~(WS_THICKFRAME | WS_MAXIMIZEBOX);
		SetWindowLong(hwnd, GWL_STYLE, static_cast<LONG>(style));
		SetWindowPos(hwnd, nullptr, 0, 0, 0, 0, SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_FRAMECHANGED);
	}
} // namespace

namespace Editor
{
	class DX11Editor :
		public Core::IPlugin
	{
	public:
		const char* GetName() override { return "DX11Editor"; }

		// Borrowed play-session services. Game plugins can use these without linking Editor.dll.
		void* QueryInterface(const char* name) noexcept override
		{
			if (!name)
				return nullptr;
			if (std::strcmp(name, "GameScene") == 0)
				return mGuiReady ? EditorSceneManager::GetInstance()->GetCurrentScene() : nullptr;
			if (std::strcmp(name, "InputDevice") == 0)
				return static_cast<InputSystem::IInputDevice*>(mInputDevice);
			if (std::strcmp(name, Renderer::GAME_CAMERA_INTERFACE) == 0)
				return static_cast<Renderer::ICamera*>(mGameCamera);
			return nullptr;
		}

	public:
		/// @brief Initializes the services and state required before this object's runtime lifecycle begins.
		/// @throws std::runtime_error If the operation encounters the failure condition checked by this implementation.
		void Initialize() override;
		/// @brief Calls Initialize on every component registered to this plugin.
		void InitializeComponents() override {}

	public:
		/// @brief Returns the is updating game used by this d3 d11 editor.
		/// @return Current value of the is updating game flag.
		bool GetIsUpdatingGame() const { return mIsUpdatingGame; }
		/// @brief Returns the editor window used by this d3 d11 editor.
		/// @return Borrowed access to the editor window.
		DX11::DX11Window* GetEditorWindow() { return mEditorWin; }

		/// @brief Updates the is updating game used by subsequent operations.
		/// @param isUpdating Replacement is updating game.
		void SetIsUpdatingGame(bool isUpdating) { mIsUpdatingGame = isUpdating; }

	public:
		/// @brief Initializes the editor plugin's windows, cameras, and services.
		DX11Editor();
		/// @brief Releases the resources managed by this instance during destruction.
		~DX11Editor() override;

	public:
		inline static Core::CHUNK_IS_SAVED_FUNC gGetChunkISSavedFunc = nullptr;

	private:
		DX11::DX11Window*		 mEditorWin;
		DX11::DX11Window*		 mGameWin;
		DX11::DX11Renderer*	 mRenderer;
		DX11::DX11InputDevice* mInputDevice;
		DX11::WNDPROC_Params*	 wndprocParams;
		DX11::ViewportRenderer* mViewport;

		DX11::Camera*		  mGameCamera;
		Editor::EditorCamera* mEditorCamera;

		bool				  mIsUpdatingGame;
		bool				  mIsResizingWindow;
		Common::FTDS::String* mEditorDataFileName;

	private:
		// These member functions are to be included in Initialize()
		/// @brief Initializes the ImGui state and platform/rendering backend bindings.
		/// @return True if the operation succeeds or the tested condition holds; otherwise false.
		bool InitGUI();
		bool mGuiReady = false;

	private:
		// GameLoop functions
		/// @brief Registers a component for plugin-managed lifecycle processing.
		/// @param comp Component instance associated with the actor or plugin.
		void RegisterComponent(Common::IComponent* comp) override { (void)comp; }
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		/// @note Unnamed parameter (std::ofstream&): reserved by this interface or unused by this implementation.
		/// @note Writes to the supplied stream at its current position.
		void SaveProperties(std::ofstream&) override {}
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		/// @note Unnamed parameter (std::ifstream&): reserved by this interface or unused by this implementation.
		/// @note Advances the stream position and updates the destination state.
		void LoadProperties(std::ifstream&) override {}
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		void Setup() override {}
		/// @brief Dispatches input for the current frame to the relevant engine objects.
		void ProcessInput() override;
		/// @brief Advances frame-dependent state using the current time step.
		/// @param deltaTime Elapsed frame time in seconds.
		void Update(float deltaTime) override;
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		/// @note Unnamed parameter (float): reserved by this interface or unused by this implementation.
		void LateUpdate(float) override;
		/// @brief Submits this object's graphics work for the current frame.
		void Render() override;
		/// @brief Draws active scene components into the currently bound render target.
		/// @param renderer Renderer providing the graphics device and current render state.
		/// @param camera Camera supplying the view and projection for this draw.
		/// @param editorPass True to call EditorRender; false to call Render.
		void RenderScene(Core::IRenderer* renderer, Core::ICamera* camera, bool editorPass);
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		void ProcessEvent() override {}
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		void ShutDown() override {}

	protected:
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		/// @note Unnamed parameter (std::ifstream&): reserved by this interface or unused by this implementation.
		void LoadManagerData(std::ifstream&) override {}
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		/// @note Unnamed parameter (std::ifstream&): reserved by this interface or unused by this implementation.
		void LoadResourceData(std::ifstream&) override {}

		// static LRESULT CALLBACK WinProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam);
	};

	/// @brief Initializes the services and state required before this object's runtime lifecycle begins.
	/// @throws std::runtime_error If the operation encounters the failure condition checked by this implementation.
	void DX11Editor::Initialize()
	{
		if (mEditorWin)
			return;

		gGetChunkISSavedFunc = Core::GetFunc<Core::CHUNK_IS_SAVED_FUNC>(Common::DLLPath::CORE_EDITOR, Core::ProcName::GetChunkIsSaved);

		IPlugin* d3d11Plugin = nullptr;
		if (auto* plugins = Core::GetAvailablePlugins())
			for (auto it = plugins->Begin(); it != plugins->End(); ++it)
				if (*it && Common::IsGraphicsPluginRegistryKey((*it)->Key()))
				{
					d3d11Plugin = (*it)->Value();
					break;
				}
		if (!d3d11Plugin)
			throw std::runtime_error("Editor requires the attached DX11 plugin");

		Core::IGraphicsFactory* graphicsFac = static_cast<Core::IGraphicsFactory*>(d3d11Plugin->QueryInterface("GraphicsFactory"));
		Core::IInputSysFactory* inputFac	= static_cast<Core::IInputSysFactory*>(d3d11Plugin->QueryInterface("InputFactory"));
		if (!graphicsFac || !inputFac)
			throw std::runtime_error("DX11 plugin is missing editor graphics or input services");

		DX11::CREATE_VP_RENDERER createVPRendererFunc = Core::GetFunc<DX11::CREATE_VP_RENDERER>(Common::DLLPath::DX11, Core::ProcNames::DX11::CREATE_VP_RENDERER);
		// DX11::CREATE_WINDOW_PROC	 createWindowFunc	   = Core::GetFunc<DX11::CREATE_WINDOW_PROC>(Common::DLLPath::DX11_EDITOR, DX11::PluginKey::CREATE_DX11_WINDOW);
		// DX11::CREATE_RENDERER		 createRendererFunc	   = Core::GetFunc<DX11::CREATE_RENDERER>(Common::DLLPath::DX11_EDITOR, DX11::PluginKey::CREATE_RENDERER);
		// DX11::CREATE_INPUTDEVICE	 createInputDeviceFunc = Core::GetFunc<DX11::CREATE_INPUTDEVICE>(Common::DLLPath::DX11_EDITOR, DX11::PluginKey::CREATE_INPUTDEVICE);

		wndprocParams = DBG_NEW DX11::WNDPROC_Params{ mEditorWin, mInputDevice, mRenderer, &mIsResizingWindow };
		mEditorWin	  = static_cast<DX11::DX11Window*>(graphicsFac->CreateAppWindow("Foxtrot Editor", 1280, 720, nullptr, WinProc, wndprocParams));
		if (DX11::FTRectArea* editorArea = static_cast<DX11::FTRectArea*>(mEditorWin->GetRenderArea()))
			editorArea->Set(0.f, 0.f, 1280.f, 720.f, 0.f);
		mRenderer	  = reinterpret_cast<DX11::DX11Renderer*>(graphicsFac->CreateRenderer(mEditorWin));

		mViewport = createVPRendererFunc();
		mViewport->InitializeTexture(mRenderer, 1280.f, 720.f);

		mGameWin = static_cast<DX11::DX11Window*>(graphicsFac->CreateAppWindow("Game", 1920, 1080, nullptr, GameWinProc, nullptr));
		DisableGameWindowResize(mGameWin->GetHandle());

		if (!mGameWin->CreateSwapChain(mRenderer))
		{
			Common::Debug::LogError(__LINE__, __FILE__, "Failed to Initialize SwapChain");
			return;
		}

		if (!mEditorWin->InitializeWindowRenderer(mRenderer))
		{
			Common::Debug::LogError(__LINE__, __FILE__, "Failed to Initialize Editor FTWindow Renderer");
			return;
		}

		if (!mGameWin->InitializeWindowRenderer(mRenderer))
		{
			Common::Debug::LogError(__LINE__, __FILE__, "Failed to Initialize FTWindow Renderer");
			return;
		}

		mGameCamera = static_cast<DX11::Camera*>(graphicsFac->CreateCamera());
		mGameCamera->Initialize(mGameWin, 64, 1.8f);
		EditorSceneManager::GetInstance()->Initialize(DBG_NEW EditorScene);
		// Camera::GetInstance()->Initialize(GetGameWindow(), 64.f, 1.8f);
		mEditorCamera = DBG_NEW Editor::EditorCamera;
		mEditorCamera->Initialize(mEditorWin, 64, 1.8f);
		// DX11::DebugShapes::GetInstance()->GetCameraRect()->Initialize(GetGameRenderer());

		mInputDevice = reinterpret_cast<DX11::DX11InputDevice*>(inputFac->CreateInputDevice());

		if (!InitGUI())
		{
			throw std::runtime_error("Failed to initialize ImGui");
		}
		mGuiReady = true;
		DX11::SetEditorGuiContext(ImGui::GetCurrentContext());
		Core::SetEditorGuiContext(ImGui::GetCurrentContext());
		if (HMODULE uiModule = GetModuleHandleA("UI.dll"))
		{
			using SetContextFn = void (*)(void*);
			auto setContext	   = reinterpret_cast<SetContextFn>(GetProcAddress(uiModule, "UI_SetEditorGuiContext"));
			if (setContext)
				setContext(ImGui::GetCurrentContext());
		}
		if (HMODULE soundModule = GetModuleHandleA("Sound.dll"))
		{
			using SetContextFn = void (*)(void*);
			auto setContext	   = reinterpret_cast<SetContextFn>(GetProcAddress(soundModule, "Sound_SetEditorGuiContext"));
			if (setContext)
				setContext(ImGui::GetCurrentContext());
		}
		wndprocParams->Window	   = mEditorWin;
		wndprocParams->Renderer	   = mRenderer;
		wndprocParams->InputDevice = mInputDevice;
		Editor::EditorLayer::GetInstance()->SetViewportRenderer(mViewport);
		Editor::EditorLayer::GetInstance()->Initialize(mRenderer);

		// Look for secondary window to display editor window.
		HMONITOR secondaryMon = MonitorFromPoint(POINT{ 0, 0 }, MONITOR_DEFAULTTOPRIMARY);
		EnumDisplayMonitors(NULL, NULL, MonitorEnumProc, (LPARAM)&secondaryMon);

		MaximizeEditorOnMonitor(mEditorWin->GetHandle(), secondaryMon);
		SyncEditorWindowClientSize(mEditorWin, mRenderer);

		Core::FTCore::GetInstance()->SetIsUpdating(false);
	}

	/// @brief Dispatches input for the current frame to the relevant engine objects.
	void DX11Editor::ProcessInput()
	{
		// The editor creates its own device outside the graphics plugin's polling list.
		auto* target = mGameWin && mGameWin->GetHandle() == GetForegroundWindow() ? mGameWin : mEditorWin;
		if (mInputDevice && target)
			mInputDevice->Update(target);

		mEditorCamera->ProcessInput(mInputDevice);
	}

	void DX11Editor::LateUpdate(float deltaTime)
	{
		// if (mIsUpdatingGame)
		//{
		//	EditorSceneManager::GetInstance()->Update(deltaTime);
		//	EditorSceneManager::GetInstance()->EditorUpdate(deltaTime);
		//	SoundManager::GetInstance()->Update();
		//	Physics2D::GetInstance()->Update();
		//	CollisionManager::GetInstance()->Update();
		//	UIManager::GetInstance()->Update(deltaTime, mEditorWindow->GetInputDevice());
		// }
		// else
		//	EditorSceneManager::GetInstance()->EditorUpdate(deltaTime);
		// mGameCamera->Update(deltaTime);

		if (!Core::FTCore::GetInstance()->GetIsUpdating())
			return;

		EditorScene* scene = EditorSceneManager::GetInstance()->GetEditorScene();
		if (!scene || !scene->Actors())
			return;

		Common::FTDS::DynamicArray<Common::IActor*>* actors = scene->Actors();
		for (auto actor = actors->Begin(); actor != actors->End(); ++actor)
		{
			if (!(*actor) || !Core::IsActorActive(*actor))
				continue;

			Common::FTDS::DynamicArray<Common::IComponent*>* components = (*actor)->GetComponents();
			if (!components)
				continue;

			for (auto component = components->Begin(); component != components->End(); ++component)
			{
				if (!(*component))
					continue;

				(*component)->LateUpdate(deltaTime);
			}
		}
	}

	/// @brief Submits this object's graphics work for the current frame.
	void DX11Editor::Render()
	{
		// if (!EditorChunkLoader::GetInstance()->IsLoadingChunk())
		//{
		//	EditorSceneManager::GetInstance()->Render(renderer);
		//	// EditorSceneManager::GetInstance()->EditorRender(renderer);
		//	DebugShapes::GetInstance()->Render(renderer);
		//	LightManager::GetInstance()->Render(renderer, Camera::GetInstance());
		// }
		// GetGameWindow()->EndRender(renderer);
		// GetGameWindow()->GetSwapChain()->Present(1, 0);

		//// Renders the editor window.
		// mEditorWindow->BeginRender(renderer);
		// EditorLayer::GetInstance()->Render(renderer);
		// mEditorWindow->EndRender(renderer);

		if (mViewport && mRenderer && mEditorCamera)
		{
			DX11::FTRectArea* area =
				mEditorWin ? static_cast<DX11::FTRectArea*>(mEditorWin->GetRenderArea()) : nullptr;
			if (area && mEditorCamera->Data())
			{
				Math::FTVector2 size = area->GetSize();
				if (1.f <= size.x && 1.f <= size.y)
				{
					mEditorCamera->Data()->ResX = static_cast<unsigned int>(size.x);
					mEditorCamera->Data()->ResY = static_cast<unsigned int>(size.y);
				}
			}

			mViewport->BeginRender(mRenderer);
			RenderScene(mRenderer, mEditorCamera, true);
			DX11::DebugShapes::GetInstance()->Render(mRenderer, mEditorCamera);
			mViewport->EndRender(mRenderer);
		}

		if (mGameWin && mRenderer && mGameCamera && IsWindowVisible(mGameWin->GetHandle()))
		{
			mGameWin->BeginRender(mRenderer);
			if (mGameCamera->Data() && 0 < mGameWin->GetWidth() && 0 < mGameWin->GetHeight())
			{
				mGameCamera->Data()->ResX = mGameWin->GetWidth();
				mGameCamera->Data()->ResY = mGameWin->GetHeight();
			}
			RenderScene(mRenderer, mGameCamera, false);
			DX11::DebugShapes::GetInstance()->Render(mRenderer, mGameCamera);
			mGameWin->EndRender(mRenderer);
		}

		DX11::DebugShapes::GetInstance()->ClearFrameLines();

		if (mEditorWin && mRenderer)
		{
			mEditorWin->BeginRender(mRenderer);
			EditorLayer::GetInstance()->Render();
			mEditorWin->EndRender(mRenderer);
		}
	}

	/// @brief Draws active scene components into the currently bound render target.
	/// @param renderer Renderer providing the graphics device and current render state.
	/// @param camera Camera supplying the view and projection for this draw.
	/// @param editorPass True to call EditorRender; false to call Render.
	void DX11Editor::RenderScene(Core::IRenderer* renderer, Core::ICamera* camera, bool editorPass)
	{
		if (!renderer || !camera)
			return;

		EditorScene* scene = EditorSceneManager::GetInstance()->GetEditorScene();
		if (!scene || !scene->Actors())
			return;

		Common::FTDS::DynamicArray<Common::IActor*>* actors = scene->Actors();
		for (auto actor = actors->Begin(); actor != actors->End(); ++actor)
		{
			if (!(*actor) || !Core::IsActorActive(*actor))
				continue;

			Common::FTDS::DynamicArray<Common::IComponent*>* components = (*actor)->GetComponents();
			if (!components)
				continue;

			for (auto component = components->Begin(); component != components->End(); ++component)
			{
				if (!(*component) || Core::IsComponentRenderingSuspended(*component))
					continue;

				if (editorPass)
					(*component)->EditorRender(renderer, camera);
				else
					(*component)->Render(renderer, camera);
			}
		}

		// Runtime Instantiate() adds bullets to SceneManager's scene, not the editor scene.
		if (editorPass || !Core::SceneManager::GetInstance())
			return;

		Core::Scene* runtime = Core::SceneManager::GetInstance()->GetCurrentScene();
		if (!runtime || runtime == scene || !runtime->Actors())
			return;

		Common::FTDS::DynamicArray<Common::IActor*>* spawned = runtime->Actors();
		for (auto actor = spawned->Begin(); actor != spawned->End(); ++actor)
		{
			if (!(*actor) || !Core::IsActorActive(*actor))
				continue;

			Common::FTDS::DynamicArray<Common::IComponent*>* components = (*actor)->GetComponents();
			if (!components)
				continue;

			for (auto component = components->Begin(); component != components->End(); ++component)
			{
				if (!(*component) || Core::IsComponentRenderingSuspended(*component))
					continue;
				(*component)->Render(renderer, camera);
			}
		}
	}

	/// @brief Advances frame-dependent state using the current time step.
	/// @param deltaTime Elapsed frame time in seconds.
	void DX11Editor::Update(float deltaTime)
	{
		// if (mIsUpdatingGame)
		//{
		//	EditorSceneManager::GetInstance()->Update(deltaTime);
		//	EditorSceneManager::GetInstance()->EditorUpdate(deltaTime);
		//	SoundManager::GetInstance()->Update();
		//	Physics2D::GetInstance()->Update();
		//	CollisionManager::GetInstance()->Update();
		//	UIManager::GetInstance()->Update(deltaTime, mEditorWindow->GetInputDevice());
		// }
		// else
		//	EditorSceneManager::GetInstance()->EditorUpdate(deltaTime);
		// mGameCamera->Update(deltaTime);

		// if (Core::FTCore::GetInstance()->GetIsUpdating())
		//{
		//	EditorScene* scene = EditorSceneManager::GetInstance()->GetEditorScene();
		//	if (scene && scene->Actors())
		//	{
		//		Common::FTDS::DynamicArray<Common::IActor*>* actors = scene->Actors();
		//		for (auto actor = actors->Begin(); actor != actors->End(); ++actor)
		//		{
		//			if (!(*actor) || !(*actor)->GetIsActive())
		//				continue;

		//			Common::FTDS::DynamicArray<Common::IComponent*>* components = (*actor)->GetComponents();
		//			if (!components)
		//				continue;

		//			for (auto component = components->Begin(); component != components->End(); ++component)
		//			{
		//				if (!(*component))
		//					continue;

		//				(*component)->Update(deltaTime);
		//			}
		//		}
		//	}
		//}

		Core::ICamera* gameCam = reinterpret_cast<Core::ICamera*>(mGameCamera);
		mEditorCamera->Update(gameCam);
		EditorLayer::GetInstance()->Update(deltaTime, mEditorWin, mGameWin, mInputDevice, mRenderer, gameCam, mEditorCamera);
	}

	/// @brief Initializes the editor plugin's windows, cameras, and services.
	/// @note Initializes the :DX11Editor base or delegates to its constructor.
	DX11Editor::DX11Editor()
		: mEditorWin(nullptr)
		, mGameWin(nullptr)
		, mRenderer(nullptr)
		, mInputDevice(nullptr)
		, wndprocParams(nullptr)
		, mViewport(nullptr)
		, mGameCamera(nullptr)
		, mEditorCamera(nullptr)

		, mIsUpdatingGame(false)
		, mIsResizingWindow(false)
		, mEditorDataFileName(DBG_NEW Common::FTDS::String)
	{
	}

	/// @brief Releases the resources managed by this instance during destruction.
	DX11Editor::~DX11Editor()
	{
		// Stop window messages before ImGui teardown. The device and HWND are still alive here.
		if (mEditorWin)
			FtDetachWindowCallback(mEditorWin->GetHandle());
		if (mGameWin)
			FtDetachWindowCallback(mGameWin->GetHandle());

		if (mGuiReady)
		{
			// Destroy editor actors (and plugin-owned components) before ShutDown unloads DLLs.
			if (EditorSceneManager::GetInstance())
			{
				if (EditorScene* scene = EditorSceneManager::GetInstance()->GetEditorScene())
					scene->DeleteAll();
			}
			EditorLayer::GetInstance()->ShutDown();
			DX11::SetEditorGuiContext(nullptr);
			Core::SetEditorGuiContext(nullptr);
			if (HMODULE uiModule = GetModuleHandleA("UI.dll"))
			{
				using SetContextFn = void (*)(void*);
				auto setContext	   = reinterpret_cast<SetContextFn>(GetProcAddress(uiModule, "UI_SetEditorGuiContext"));
				if (setContext)
					setContext(nullptr);
			}
			if (HMODULE soundModule = GetModuleHandleA("Sound.dll"))
			{
				using SetContextFn = void (*)(void*);
				auto setContext	   = reinterpret_cast<SetContextFn>(GetProcAddress(soundModule, "Sound_SetEditorGuiContext"));
				if (setContext)
					setContext(nullptr);
			}
			mGuiReady = false;
		}

		CommandHistory::GetInstance()->ShutDown();
		CommandHistory::Destroy();
		EditorEventManager::Destroy();
		ComponentRegistry::Destroy();
		EditorSceneManager::Destroy();
		ChunkLoader::Destroy();
		EditorLayer::Destroy();
		EditorShapes::Destroy();
		delete mEditorCamera;
		mEditorCamera = nullptr;
		DX11::DestroyViewportRenderer(mViewport);
		mViewport = nullptr;
		delete wndprocParams;
		wndprocParams = nullptr;
		delete mInputDevice;
		mInputDevice = nullptr;
		delete mEditorDataFileName;
		mEditorDataFileName = nullptr;
		// Windows and the game camera are owned by the graphics plugin.
	}

	/// @brief Initializes the ImGui state and platform/rendering backend bindings.
	/// @return True if the operation succeeds or the tested condition holds; otherwise false.
	bool DX11Editor::InitGUI()
	{
		IMGUI_CHECKVERSION();
		ImGui::CreateContext();
		ImGuiIO& io = ImGui::GetIO();
		(void)io;
		io.ConfigFlags |= ImGuiConfigFlags_NavEnableKeyboard;
		io.ConfigFlags |= ImGuiConfigFlags_DockingEnable;
		io.ConfigWindowsMoveFromTitleBarOnly = true;
		// io.ConfigFlags |= ImGuiConfigFlags_ViewportsEnable;
		io.DisplaySize			   = ImVec2(float(mEditorWin->GetWidth()), float(mEditorWin->GetHeight()));
		io.ConfigDpiScaleFonts	   = true;
		io.ConfigDpiScaleViewports = true;
		// io.FontGlobalScale		   = 1.5f;

		// ImGuiStyle& style = ImGui::GetStyle();
		// style.ScaleAllSizes(2.0f);

		ImGui::StyleColorsDark();
		if (!ImGui_ImplWin32_Init(mEditorWin->GetHandle()))
		{
			ImGui::DestroyContext();
			return false;
		}
		if (!ImGui_ImplDX11_Init(
				mRenderer->GetDevice().Get(),
				mRenderer->GetContext().Get()))
		{
			ImGui_ImplWin32_Shutdown();
			ImGui::DestroyContext();
			return false;
		}
		return true;
	}
} // namespace Editor

/// @brief Dispatches native window messages for input and window lifecycle handling.
/// @param hwnd Native window receiving the message.
/// @param msg Windows message containing input or window data.
/// @param wParam Message-specific Windows parameter.
/// @param lParam Message-specific Windows parameter.
/// @return Dispatches native window messages for input and window lifecycle handling.
LRESULT CALLBACK WinProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (ImGui_ImplWin32_WndProcHandler(hwnd, msg, wParam, lParam))
		return true;

	DX11::WNDPROC_Params* params = nullptr;
	if (msg == WM_NCCREATE)
	{
		auto* cs = reinterpret_cast<CREATESTRUCT*>(lParam);
		params	 = static_cast<DX11::WNDPROC_Params*>(cs->lpCreateParams);
		SetWindowLongPtr(hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(params));
	}
	else
	{
		// Retrieve the pointer on every message
		params = reinterpret_cast<DX11::WNDPROC_Params*>(
			GetWindowLongPtr(hwnd, GWLP_USERDATA));
	}

	switch (msg)
	{
		case WM_CLOSE:
		{
			bool unsavedChunk = false;
			if (DX11Editor::gGetChunkISSavedFunc && !DX11Editor::gGetChunkISSavedFunc())
			{
				Core::GET_CHUNK_PATH_FUNC getChunkPath = Core::GetFunc<Core::GET_CHUNK_PATH_FUNC>(
					Common::DLLPath::CORE_EDITOR,
					Core::ProcName::GetChunkPath);
				Common::FTDS::String* chunkPath = getChunkPath ? getChunkPath() : nullptr;
				unsavedChunk					= chunkPath && !chunkPath->IsEmpty();
			}

			if (unsavedChunk)
				EditorLayer::GetInstance()->SetErrorType(ErrorType::ChunkNotSaved);
			else
				Core::FTCore::GetInstance()->SetIsRunning(false);
			return 0;
		}
	}

	return DefWindowProc(hwnd, msg, wParam, lParam);
}

#include "Plugin/EditorExports.h"

extern "C"
{
	/// @brief Allocates the plugin implementation exported by this module.
	/// @param name Name used to identify the requested object or interface.
	/// @return Created plugin instance or resource.
	EDITOR_API Common::IPlugin* CreatePlugin(const char* name)
	{
		(void)name;
		return DBG_NEW Editor::DX11Editor();
	}
}
// Preserve the unsaved-scene close check without feeding a second HWND's mouse
// coordinates into the editor window's ImGui backend.
/// @brief Dispatches native window messages to the game window's input and lifecycle handlers.
/// @param hwnd Native window receiving the message.
/// @param msg Windows message containing input or window data.
/// @param wParam Message-specific Windows parameter.
/// @param lParam Message-specific Windows parameter.
/// @return Dispatches native window messages to the game window's input and lifecycle handlers.
LRESULT CALLBACK GameWinProc(HWND hwnd, UINT msg, WPARAM wParam, LPARAM lParam)
{
	if (msg == WM_CLOSE)
		return WinProc(hwnd, msg, wParam, lParam);
	return DefWindowProc(hwnd, msg, wParam, lParam);
}

/*
 * Project: Foxtrot Engine
 * Author: Unattributed
 * Last Updated: 2026-12-29T12:45:59.1675259+09:00
 */
#include "Manager/AnimationManager.h"
#include "Manager/DebugShapes.h"
#include "Manager/LightManager.h"
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include "Plugin/IPlugin.h"
#include "Factory/IGraphicsFactory.h"
#include "Factory/IComponentFactory.h"
#include "FTDS/Static/HashMap.h"
#include "Factory/IInputSysFactory.h"
#include "Plugin/DX11Exports.h"

#include "Actor/IActor.h"
#include "Actor/ActorData.h"
#include "EventSystem/EventFunctions.h"
#include "InputSystem/DX11InputDevice.h"
#include "Utility/WinInputLoader.h"
#include "Renderer/DX11Renderer.h"
#include "Renderer/DX11Window.h"
#include "Renderer/Camera.h"
#include "Renderer/IDebugDraw.h"
#include "FTDS/Dynamic/DynamicArray.h"
#include "Renderer/FTRectArea.h"
#include "FileSystem/FileTypes.h"
#include "FileSystem/FileIOHelper.h"
#include "Manager/SceneManager.h"
#include "Manager/ResourceManager.h"
#include "Plugin/PluginKey.h"
#include "FileSystem/DLLPath.h"

#include "Component/DX11Component.h"
#include "Core/FTCore.h"
#include "Manager/PluginManager.h"
#include "Manager/DirectoryHelper.h"

#ifdef FOXTROT_EDITOR
	#include "Plugin/IEditorResourceService.h"
	#include "ResourceSystem/SupportedResources.h"
#endif // FOXTROT_EDITOR

namespace DX11
{
	namespace ChunkKey
	{
		namespace Plugin
		{
			constexpr const char* DX11 = "FoxtrotDX11";
		}
	} // namespace ChunkKey

#ifdef FOXTROT_EDITOR
	class DX11EditorResourceService final :
		public Core::IEditorResourceService
	{
	public:
		bool LoadDefaultResources(const char* projDirectory, Renderer::IRenderer* renderer) noexcept override
		{
			if (renderer)
				mRenderer = renderer;
			if (!projDirectory || !*projDirectory)
				return false;

			// Contract: renderer must have been created by D3D11.
			auto* d3dRenderer =
				static_cast<DX11::DX11Renderer*>(renderer);

			try
			{
				Common::FTDS::String directory(projDirectory);
				DX11::ResourceManager::GetInstance()
					->LoadDefaultResources(
						&directory, d3dRenderer);

				return true;
			}
			catch (...)
			{
				Common::Debug::LogError(
					__LINE__, __FILE__, "Asset loading failed.");
				return false;
			}
		}

		bool LoadAllResourcesInAsset(
			const char*			 assetDirectory,
			Renderer::IRenderer* renderer) noexcept override
		{
			if (renderer)
				mRenderer = renderer;
			if (!assetDirectory || !*assetDirectory)
				return false;

			// Contract: renderer must have been created by D3D11.
			auto* d3dRenderer =
				static_cast<DX11::DX11Renderer*>(renderer);

			try
			{
				Common::FTDS::String directory(assetDirectory);
				DX11::ResourceManager::GetInstance()
					->LoadAllResourcesInAsset(
						&directory, d3dRenderer);

				return true;
			}
			catch (...)
			{
				Common::Debug::LogError(
					__LINE__, __FILE__, "Asset loading failed.");
				return false;
			}
		}

		void DisplayLoadedResources() override
		{
			DX11::ResourceManager::GetInstance()->EditorUIUpdate();
		}

		/// @brief Writes referenced graphics resources into the chunk stream.
		/// @param ofs Output stream receiving the serialized data.
		void SaveReferencedResources(std::ofstream& ofs) override
		{
			ResourceManager* resources = ResourceManager::GetInstance();
			resources->GetSpriteAnimations()->SaveReferencedResourcesToChunk(ofs);
			resources->GetSpineAnimations()->SaveReferencedResourcesToChunk(ofs);
			resources->GetMaterials()->SaveReferencedResourcesToChunk(ofs);
			resources->GetMeshGroups()->SaveReferencedResourcesToChunk(ofs);
			resources->GetVertexShaders()->SaveReferencedResourcesToChunk(ofs);
			resources->GetGeometryShaders()->SaveReferencedResourcesToChunk(ofs);
			resources->GetPixelShaders()->SaveReferencedResourcesToChunk(ofs);
			resources->GetSprites()->SaveReferencedResourcesToChunk(ofs);
			resources->GetTileMaps()->SaveReferencedResourcesToChunk(ofs);
			resources->GetPSOs()->SaveReferencedResourcesToChunk(ofs);
		}

		void LoadReferencedResources(std::ifstream& ifs) override
		{
			HMODULE			 module	   = GetModuleHandleA(Common::DLLPath::DX11);
			void*			 renderer  = mRenderer;
			ResourceManager* resources = ResourceManager::GetInstance();
			resources->GetPSOs()->LoadReferencedResourcesFromChunk(ifs, module, renderer);
			resources->GetTileMaps()->LoadReferencedResourcesFromChunk(ifs, module, renderer);
			resources->GetSprites()->LoadReferencedResourcesFromChunk(ifs, module, renderer);
			resources->GetPixelShaders()->LoadReferencedResourcesFromChunk(ifs, module, renderer);
			resources->GetGeometryShaders()->LoadReferencedResourcesFromChunk(ifs, module, renderer);
			resources->GetVertexShaders()->LoadReferencedResourcesFromChunk(ifs, module, renderer);
			resources->GetMeshGroups()->LoadReferencedResourcesFromChunk(ifs, module, renderer);
			resources->GetMaterials()->LoadReferencedResourcesFromChunk(ifs, module, renderer);
			resources->GetSpineAnimations()->LoadReferencedResourcesFromChunk(ifs, module, renderer);
			resources->GetSpriteAnimations()->LoadReferencedResourcesFromChunk(ifs, module, renderer);
		}

	private:
		Renderer::IRenderer* mRenderer = nullptr;
	};

#endif

	class DebugDraw final : public Renderer::IDebugDraw
	{
	public:
		void DrawLine(const Math::FTVector3& start, const Math::FTVector3& end, const Math::FTVector3& color) override
		{
			DebugShapes::GetInstance()->DrawLine(start, end, color);
		}
	};

	class DX11Plugin :
		public Core::IPlugin,
		public Core::IGraphicsFactory
	{
	public:
		const char* GetName() override { return "FoxtrotDX11"; }

	public:
		/// @brief Registers a component for plugin-managed lifecycle processing.
		/// @param comp Component instance associated with the actor or plugin.
		virtual void RegisterComponent(Common::IComponent* comp) override;
		void		 UnregisterComponent(Common::IComponent* comp);
		/// @brief Drops registered component pointers without deleting the components.
		virtual void ClearRegisteredComponents() override;

		/// @brief Looks up an optional named interface implemented by this plugin.
		/// @param name Name used to identify the requested object or interface.
		/// @return Borrowed interface pointer, or nullptr when the interface is unsupported.
		void* QueryInterface(const char* name) noexcept override
		{
			if (std::strcmp(name, "GraphicsFactory") == 0)
				return static_cast<Core::IGraphicsFactory*>(this);
			if (std::strcmp(name, "InputFactory") == 0)
				return GetWinInputSysFactory();
			if (std::strcmp(name, "InputDevice") == 0)
			{
				if (mInputDevices && 0 < mInputDevices->GetSize())
					return static_cast<InputSystem::IInputDevice*>(mInputDevices->At(0));
				return nullptr;
			}
			if (std::strcmp(name, Renderer::GAME_CAMERA_INTERFACE) == 0)
				return static_cast<Renderer::ICamera*>(mCamera);
			if (std::strcmp(name, Renderer::DEBUG_DRAW_INTERFACE) == 0)
			{
				static DebugDraw draw;
				return static_cast<Renderer::IDebugDraw*>(&draw);
			}
			if (std::strcmp(name, Renderer::RENDERER_INTERFACE) == 0)
				return static_cast<Renderer::IRenderer*>(mRenderer);

#ifdef FOXTROT_EDITOR
			if (std::strcmp(name, Core::IEditorResourceService::INTERFACE_NAME) == 0)
				return static_cast<Core::IEditorResourceService*>(mEditorResources);
#endif // FOXTROT_EDITOR
			return nullptr;
		}

	public:
		/// @brief Creates a native application window with the requested client dimensions and render area.
		/// @param title Window title or dialog caption.
		/// @param width Width of the window, texture, or geometry.
		/// @param height Height of the window, texture, or geometry.
		/// @param renderArea Area of the window used for rendering.
		/// @return Borrowed pointer to the subsystem retained by this plugin.
		/// @note The plugin manages the returned object's lifetime.
		virtual Renderer::IWindow* CreateAppWindow(
			const char*		   title,
			unsigned int	   width,
			unsigned int	   height,
			Renderer::IRenderArea* renderArea) override;

		/// @brief Creates a native application window with the requested client dimensions and render area.
		/// @param title Window title or dialog caption.
		/// @param width Width of the window, texture, or geometry.
		/// @param height Height of the window, texture, or geometry.
		/// @param rndArea Area used for rendering.
		/// @param wndProc Window procedure receiving native messages.
		/// @param wndProcParams Opaque context forwarded to the window procedure.
		/// @return Borrowed pointer to the subsystem retained by this plugin.
		/// @note The plugin manages the returned object's lifetime.
		virtual Renderer::IWindow* CreateAppWindow(
			const char*		   title,
			unsigned int	   width,
			unsigned int	   height,
			Renderer::IRenderArea* rndArea,
			WNDPROC				   wndProc,
			void*				   wndProcParams) override;

		/// @brief Creates the graphics renderer associated with the application window.
		/// @param window Window used by the operation.
		/// @return Borrowed pointer to the subsystem retained by this plugin.
		/// @note The plugin manages the returned object's lifetime.
		virtual Renderer::IRenderer* CreateRenderer(Renderer::IWindow* window) override;
		/// @brief Creates a camera instance for scene rendering.
		/// @return Borrowed pointer to the subsystem retained by this plugin.
		/// @note The plugin manages the returned object's lifetime.
		virtual Renderer::ICamera* CreateCamera() override;
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		/// @param ofs Output stream receiving the serialized data.
		/// @note Writes to the supplied stream at its current position.
		void SaveProperties(std::ofstream& ofs) override;
		/// @brief Restores this object's persistent properties from a .chunk stream.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		/// @note Advances the stream position and updates the destination state.
		void LoadProperties(std::ifstream& ifs) override;

	public:
		/// @brief Initializes the services and state required before this object's runtime lifecycle begins.
		/// ///////////////////////////////
		/// /// Initialization Phase //////
		/// ///////////////////////////////
		virtual void Initialize() override;
		void		 InitializeManagers(DX11Renderer* renderer);
		/// @brief Calls Initialize on every component registered to this plugin.
		virtual void InitializeComponents() override;
		/// @brief Updates the up used by subsequent operations.
		virtual void Setup() override;

		/// @brief Dispatches input for the current frame to the relevant engine objects.
		/// ////////////////////
		/// /// Game Loop //////
		/// ////////////////////
		virtual void ProcessInput() override;
		/// @brief Advances frame-dependent state using the current time step.
		/// @param deltaTime Elapsed frame time in seconds.
		virtual void Update(float deltaTime) override;
		/// @brief Runs the post-update lifecycle phase after ordinary frame updates.
		/// @param deltaTime Elapsed frame time in seconds.
		virtual void LateUpdate(float deltaTime) override;
		/// @brief Submits this object's graphics work for the current frame.
		virtual void Render() override;
		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		virtual void ProcessEvent() override;

		/// @brief Provides an empty lifecycle or extension hook for this implementation.
		/// ////////////////////////////
		/// /// Termination Phase //////
		/// ////////////////////////////
		virtual void ShutDown() override;

	public:
		/// @brief Initializes the Direct3D plugin's component and graphics service state.
		/// @param name Name used to identify the requested object or interface.
		DX11Plugin(const char* name);
		/// @brief Releases the resources managed by this instance during destruction.
		~DX11Plugin() override;

		/// @brief Returns the plugin instance created by the module factory.
		/// @return Borrowed plugin pointer, or nullptr before the module is created.
		static DX11Plugin* GetInstance();

	protected:
		/// @brief Restores plugin manager state from the chunk stream.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		virtual void LoadManagerData(std::ifstream& ifs) override;
		/// @brief Restores plugin resource state from the chunk stream.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		virtual void LoadResourceData(std::ifstream& ifs) override;

	private:
		Common::FTDS::DynamicArray<InputSystem::IInputDevice*>* mInputDevices;
		DX11::DX11Renderer*								  mRenderer;
		Common::FTDS::DynamicArray<DX11::DX11Window*>*	  mWindows;
		DX11::Camera*										  mCamera;
		bool												  mFrameOpen = false;

		Common::FTDS::DynamicArray<Common::IComponent*>* mRegisteredComps;
#ifdef FOXTROT_EDITOR
		DX11::DX11EditorResourceService* mEditorResources = nullptr;
#endif

		void ReleaseOwnedResources();

		bool				mResourcesReleased = false;
		static DX11Plugin* mInstance;
	};

	DX11Plugin* DX11Plugin::mInstance = nullptr;

	/// @brief Creates a camera instance for scene rendering.
	/// @return Borrowed pointer to the subsystem retained by this plugin.
	/// @note The plugin manages the returned object's lifetime.
	Renderer::ICamera* DX11Plugin::CreateCamera()
	{
		mCamera = DBG_NEW DX11::Camera;
		return mCamera;
	}

	/// @brief Creates the native input device used by the engine.
	/// @return Borrowed pointer to the subsystem retained by this plugin.
	/// @note The plugin manages the returned object's lifetime.
	static InputSystem::IInputDevice* CreateAndTrackInputDevice(Common::FTDS::DynamicArray<InputSystem::IInputDevice*>* devices)
	{
		Core::IInputSysFactory* factory = GetWinInputSysFactory();
		if (!factory || !devices)
			return nullptr;
		InputSystem::IInputDevice* device = factory->CreateInputDevice();
		if (device)
			devices->PushBack(device);
		return device;
	}

	/// @brief Creates the graphics renderer associated with the application window.
	/// @param window Window used by the operation.
	/// @return Borrowed pointer to the subsystem retained by this plugin.
	/// @note The plugin manages the returned object's lifetime.
	Renderer::IRenderer* DX11Plugin::CreateRenderer(Renderer::IWindow* window)
	{
		DX11::DX11Renderer* renderer = DBG_NEW DX11::DX11Renderer(window);
		mRenderer					   = renderer;
		InitializeManagers(renderer);
		return renderer;
	}

	/// @brief Registers a component for plugin-managed lifecycle processing.
	/// @param comp Component instance associated with the actor or plugin.
	void DX11Plugin::RegisterComponent(Common::IComponent* comp)
	{
		if (auto* backend = dynamic_cast<DX11::DX11Component*>(comp))
			mRegisteredComps->PushBack(backend);
	}

	void DX11Plugin::UnregisterComponent(Common::IComponent* comp)
	{
		if (!mRegisteredComps || !comp)
			return;

		for (size_t index = mRegisteredComps->GetSize(); 0 < index; --index)
		{
			if (mRegisteredComps->At(index - 1) != comp)
				continue;
			mRegisteredComps->Erase(index - 1);
		}
	}

	/// @brief Registers a component for plugin-managed lifecycle processing.
	void RegisterOwnedComponent(Common::IComponent* comp)
	{
		if (DX11Plugin* plugin = DX11Plugin::GetInstance())
			plugin->RegisterComponent(comp);
	}

	/// @brief Removes a component from plugin-managed lifecycle processing.
	void UnregisterOwnedComponent(Common::IComponent* comp)
	{
		if (DX11Plugin* plugin = DX11Plugin::GetInstance())
			plugin->UnregisterComponent(comp);
	}

	/// @brief Drops registered component pointers without deleting the components.
	void DX11Plugin::ClearRegisteredComponents()
	{
		mRegisteredComps->Clear();
	}

	/// @brief Creates a native application window with the requested client dimensions and render area.
	/// @param title Window title or dialog caption.
	/// @param width Width of the window, texture, or geometry.
	/// @param height Height of the window, texture, or geometry.
	/// @param rndArea Area used for rendering.
	/// @return Borrowed pointer to the subsystem retained by this plugin.
	/// @note The plugin manages the returned object's lifetime.
	Renderer::IWindow* DX11Plugin::CreateAppWindow(const char* title, unsigned int width, unsigned int height, Renderer::IRenderArea* rndArea)
	{
		DX11::DX11Window* window = DBG_NEW DX11::DX11Window(title, width, height, rndArea);
		mWindows->PushBack(window);
		return window;
	}

	/// @brief Creates a native application window with the requested client dimensions and render area.
	/// @param title Window title or dialog caption.
	/// @param width Width of the window, texture, or geometry.
	/// @param height Height of the window, texture, or geometry.
	/// @param rndArea Area used for rendering.
	/// @param wndProc Window procedure receiving native messages.
	/// @param wndProcParams Opaque context forwarded to the window procedure.
	/// @return Borrowed pointer to the subsystem retained by this plugin.
	/// @note The plugin manages the returned object's lifetime.
	Renderer::IWindow* DX11Plugin::CreateAppWindow(const char* title, unsigned int width, unsigned int height, Renderer::IRenderArea* rndArea, WNDPROC wndProc, void* wndProcParams)
	{
		DX11::DX11Window* window =
			DBG_NEW			DX11::DX11Window(title, width, height, rndArea, wndProc, static_cast<DX11::WNDPROC_Params*>(wndProcParams));
		mWindows->PushBack(window);
		return window;
	}

	/// @brief Initializes the services and state required before this object's runtime lifecycle begins.
	void DX11Plugin::Initialize()
	{
#ifndef FOXTROT_EDITOR
		if (mWindows->GetSize() == 0)
		{
			CreateAppWindow("Foxtrot", 1280, 720, nullptr);
			if (0 < mWindows->GetSize())
			{
				CreateRenderer(mWindows->At(0));
				if (mWindows->At(0))
					mWindows->At(0)->Initialize(SW_SHOW);
			}
			mCamera = static_cast<DX11::Camera*>(CreateCamera());
			mCamera->Initialize(mWindows->At(0), 64, 1.8f);
			// Standalone chunk loading skips plugin resource data. Even an art-free
			// scene needs the default shaders to render queued debug lines.
			Common::FTDS::String assets = *Core::DirectoryHelper::GetInstance()->GetAssetPath();
			if (assets.IsEmpty())
				assets = ".\\Assets\\";
			if (std::filesystem::is_regular_file(std::filesystem::path(assets.C_Str()) / "DefaultRes/Shaders/DebugLineVS.hlsl"))
				ResourceManager::GetInstance()->LoadDefaultResources(&assets, mRenderer);
			CreateAndTrackInputDevice(mInputDevices);
		}
#else
		if (!mEditorResources)
			mEditorResources = DBG_NEW DX11EditorResourceService;
#endif
	}

	void DX11Plugin::InitializeManagers(DX11Renderer* renderer)
	{
		DebugShapes::GetInstance()->Initialize(renderer);
		AnimationManager::GetInstance()->Initialize(renderer);
	}

	/// @brief Calls Initialize on every component registered to this plugin.
	void DX11Plugin::InitializeComponents()
	{
		for (auto iter = mRegisteredComps->Begin(); iter != mRegisteredComps->End(); ++iter)
		{
			if (!*iter)
				continue;
			(*iter)->Initialize();
		}
	}

	/// @brief Updates the up used by subsequent operations.
	void DX11Plugin::Setup()
	{
		for (auto iter = mRegisteredComps->Begin(); iter != mRegisteredComps->End(); ++iter)
		{
			if (!*iter)
				continue;
			(*iter)->Setup();
		}
	}

	/// @brief Dispatches input for the current frame to the relevant engine objects.
	void DX11Plugin::ProcessInput()
	{
		size_t i = 0;
		for (auto iter = mWindows->Begin(); iter != mWindows->End(); ++iter)
		{
			if (!(*iter))
				mWindows->Erase(i);
			++i;
		}

		for (auto input = mInputDevices->Begin(); input != mInputDevices->End(); ++input)
		{
			// Poll once per device/frame, using the focused window's client space.
			auto* target = mWindows->GetSize() ? mWindows->At(0) : nullptr;
			for (auto win = mWindows->Begin(); win != mWindows->End(); ++win)
				if ((*win)->GetHandle() == GetForegroundWindow())
					target = *win;
			if (target)
				(*input)->Update(target);
		}
	}

	/// @brief Advances frame-dependent state using the current time step.
	/// @param deltaTime Elapsed frame time in seconds.
	void DX11Plugin::Update(float deltaTime)
	{
		if (!Core::FTCore::GetInstance()->GetIsUpdating())
			return;

		for (auto iter = mRegisteredComps->Begin(); iter != mRegisteredComps->End(); ++iter)
		{
			Common::IActor* owner = (*iter)->GetOwner();
			if (!owner || !Core::IsActorActive(owner))
				continue;
			(*iter)->Update(deltaTime);
		}
	}

	/// @brief Runs the post-update lifecycle phase after ordinary frame updates.
	/// @param deltaTime Elapsed frame time in seconds.
	void DX11Plugin::LateUpdate(float deltaTime)
	{
		if (!Core::FTCore::GetInstance()->GetIsUpdating())
			return;

		for (auto iter = mRegisteredComps->Begin(); iter != mRegisteredComps->End(); ++iter)
		{
			Common::IActor* owner = (*iter)->GetOwner();
			if (!owner || !Core::IsActorActive(owner))
				continue;
			(*iter)->LateUpdate(deltaTime);
		}
	}

	/// @brief Submits this object's graphics work for the current frame.
	void DX11Plugin::Render()
	{
#ifdef FOXTROT_EDITOR
		return; // Editor owns presentation of its windows.
#endif
		for (auto iter = mWindows->Begin(); iter != mWindows->End(); ++iter)
		{
			// mGameRenderer->RenderClear(mWindow);
			(*iter)->BeginRender(mRenderer);
			for (auto iter = mRegisteredComps->Begin(); iter != mRegisteredComps->End(); ++iter)
			{
				if (!(*iter) || Core::IsComponentRenderingSuspended(*iter))
					continue;
				Common::IActor* owner = (*iter)->GetOwner();
				if (!owner || !Core::IsActorActive(owner))
					continue;
				(*iter)->Render(mRenderer, mCamera);
			}
			DebugShapes::GetInstance()->Render(mRenderer, mCamera);
		}
		DebugShapes::GetInstance()->ClearFrameLines();
		mFrameOpen = true;
	}

	/// @brief Provides an empty lifecycle or extension hook for this implementation.
	void DX11Plugin::ProcessEvent()
	{
#ifdef FOXTROT_EDITOR
		return;
#else
		if (!mFrameOpen || !mWindows || !mRenderer)
			return;

		for (auto iter = mWindows->Begin(); iter != mWindows->End(); ++iter)
			(*iter)->EndRender(mRenderer);
		mFrameOpen = false;
#endif
	}

	/// @brief Provides an empty lifecycle or extension hook for this implementation.
	/// @param ofs Output stream receiving the serialized data.
	/// @note Writes to the supplied stream at its current position.
	void DX11Plugin::SaveProperties(std::ofstream& ofs)
	{
		// Common::FTDS::String dataPath = DX11::PluginKey::D3D11;
		// dataPath.Append(Common::FileTypes::PLUGIN_DATA);
		// std::ofstream ofs(dataPath.C_Str());

		// if (ofs.good())
		//{
		//	FileIOHelper::BeginDataPackSave(ofs, Core::ChunkKey::Plugin::PLUGIN_DATA);

		//	mCamera->SaveProperties(ofs);

		//	FileIOHelper::BeginDataPackSave(ofs, Core::ChunkKey::FTWindow::WINDOW_DATA);
		//	for (auto iter = mWindows->Begin(); iter != mWindows->End(); ++iter)
		//	{
		//		FileIOHelper::BeginDataPackSave(ofs, (*iter)->GetTitle());
		//		FileIOHelper::SaveUnsignedInt(ofs, Core::ChunkKey::FTWindow::WIDTH, (*iter)->GetWidth());
		//		FileIOHelper::SaveUnsignedInt(ofs, Core::ChunkKey::FTWindow::HEIGHT, (*iter)->GetHeight());

		//		HMODULE			mod	 = GetModuleHandleA(Common::DLLPath::CORE_EDITOR);
		//		FARPROC			proc = GetProcAddress(mod, DX11::PluginKey::SAVE_PROPERTIES);
		//		FTRECTAREA_SAVE func = reinterpret_cast<FTRECTAREA_SAVE>(proc);
		//		func(ofs, (*iter)->GetRenderArea());
		//		FileIOHelper::EndDataPackSave(ofs, (*iter)->GetTitle());
		//	}
		//	FileIOHelper::EndDataPackSave(ofs, Core::ChunkKey::FTWindow::WINDOW_DATA);

		//	FileIOHelper::EndDataPackSave(ofs, Core::ChunkKey::Plugin::PLUGIN_DATA);
		//}
	}

	/// @brief Restores this object's persistent properties from a .chunk stream.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	/// @note Advances the stream position and updates the destination state.
	void DX11Plugin::LoadProperties(std::ifstream& ifs)
	{
		LoadManagerData(ifs);
		LoadResourceData(ifs);
	}

	/// @brief Provides an empty lifecycle or extension hook for this implementation.
	void DX11Plugin::ReleaseOwnedResources()
	{
		if (mResourcesReleased)
			return;
		mResourcesReleased = true;

#ifdef FOXTROT_EDITOR
		delete mEditorResources;
		mEditorResources = nullptr;
#endif
		DX11::ResourceManager::Destroy();
		DX11::AnimationManager::Destroy();
		DX11::DebugShapes::Destroy();
		DX11::LightManager::Destroy();
		if (mRegisteredComps)
		{
			delete mRegisteredComps;
			mRegisteredComps = nullptr;
		}
		if (mInputDevices)
		{
			for (auto it = mInputDevices->Begin(); it != mInputDevices->End(); ++it)
				delete *it;
			delete mInputDevices;
			mInputDevices = nullptr;
		}
		delete mCamera;
		mCamera = nullptr;
		if (mRenderer && mRenderer->GetContext())
			mRenderer->GetContext()->ClearState();
		if (mWindows)
		{
			for (auto it = mWindows->Begin(); it != mWindows->End(); ++it)
				delete *it;
			delete mWindows;
			mWindows = nullptr;
		}
		delete mRenderer;
		mRenderer = nullptr;
		ReleaseLazyWinInputModule();
	}

	void DX11Plugin::ShutDown()
	{
		ReleaseOwnedResources();
	}

	/// @brief Returns the plugin instance created by the module factory.
	/// @return Borrowed plugin pointer, or nullptr before the module is created.
	DX11Plugin* DX11Plugin::GetInstance()
	{
		return mInstance;
	}

	/// @brief Initializes the Direct3D plugin's component and graphics service state.
	/// @param name Name used to identify the requested object or interface.
	/// @note Initializes the :DX11Plugin base or delegates to its constructor.
	DX11Plugin::DX11Plugin(const char* name)
		: mRegisteredComps(DBG_NEW Common::FTDS::DynamicArray<Common::IComponent*>)
		, mInputDevices(DBG_NEW Common::FTDS::DynamicArray<InputSystem::IInputDevice*>)
		, mRenderer(nullptr)
		, mWindows(DBG_NEW Common::FTDS::DynamicArray<DX11::DX11Window*>)
		, mCamera(nullptr)
	{
		(void)name;
		mInstance = this;
		// FTRectArea* area = DBG_NEW FTRectArea(0.f, 0.f, 500.f, 500.f);
		// CreateDX11Window("Hello!", 500, 500, area);
		// CreateInputDevice();
	}

	/// @brief Releases the resources managed by this instance during destruction.
	DX11Plugin::~DX11Plugin()
	{
		if (mInstance == this)
			mInstance = nullptr;
		ReleaseOwnedResources();
	}

	/// @brief Restores plugin manager state from the chunk stream.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	void DX11Plugin::LoadManagerData(std::ifstream& ifs)
	{
		mCamera->LoadProperties(ifs);
	}

	/// @brief Restores plugin resource state from the chunk stream.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	void DX11Plugin::LoadResourceData(std::ifstream& ifs)
	{
		DX11::ResourceManager::GetInstance()->LoadDefaultResources(Core::DirectoryHelper::GetInstance()->GetAssetPath(), mRenderer);
		DX11::ResourceManager::GetInstance()->LoadResourcesFromChunk(ifs, mRenderer);
	}
} // namespace DX11

#include "FTDS/Static/FTString.h"
#include "Component/Animator.h"
#include "Component/MeshRenderer.h"
#include "Component/SpineAnimator.h"
#include "Component/SpriteRenderer.h"
#include "Component/TileMapRenderer.h"
#include "Factory/IFTResourceFactory.h"
#include "ResourceSystem/Animation/FTSpriteAnimation.h"
#include "ResourceSystem/Animation/FTSpineAnimation.h"
#include "ResourceSystem/Mesh/FTMeshGroup.h"
#include "ResourceSystem/Shader/FTVertexShader.h"
#include "ResourceSystem/Shader/FTGeometryShader.h"
#include "ResourceSystem/Shader/FTPixelShader.h"
#include "ResourceSystem/Sprite/FTSprite.h"
#include "ResourceSystem/Sprite/FTTileMap.h"
#include "ResourceSystem/Material/StandardMaterial.h"
#include "ResourceSystem/Material/SpriteAnimMat.h"
#include "ResourceSystem/DX11PSO.h"
#include "Debugging/DebugMemAlloc.h"

namespace
{
	template <typename Component>
	Common::IComponent* CreateComponent(Common::IActor* actor)
	{
		Common::IComponent* comp = CreateRegisteredComponent<Component>(actor);
		if (!comp)
			return nullptr;
		DX11::DX11Plugin* plugin = DX11::DX11Plugin::GetInstance();
		if (plugin)
			plugin->RegisterComponent(comp);
		return comp;
	}

	Common::FTResource* CreateStandardMaterial(Common::FTResourceDef& resDef, void* renderer)
	{
		if (!renderer)
			return nullptr;
		return DBG_NEW DX11::StandardMaterial(resDef, static_cast<DX11::DX11Renderer*>(renderer));
	}

	Common::FTResource* CreateSpriteAnimMaterial(Common::FTResourceDef& resDef, void* renderer)
	{
		if (!renderer)
			return nullptr;
		return DBG_NEW DX11::SpriteAnimMat(resDef, static_cast<DX11::DX11Renderer*>(renderer));
	}

	Common::FTResource* CreateUnloadedPSO(Common::FTResourceDef&, void*)
	{
		return nullptr;
	}
}

FT_EXPORT void SetComponentFactory(Common::FTDS::HashMap<Common::FTDS::String, ComponentFactoryEntry>& entries) noexcept
{
	entries.Insert(DX11::ChunkKey::Animator::NAME, CreateComponent<DX11::Animator>);
	entries.Insert(DX11::ChunkKey::MeshRenderer::NAME, CreateComponent<DX11::MeshRenderer>);
	entries.Insert(DX11::ChunkKey::SpineAnimator::NAME, CreateComponent<DX11::SpineAnimator>);
	entries.Insert(DX11::ChunkKey::SpriteRenderer::NAME, CreateComponent<DX11::SpriteRenderer>);
	entries.Insert(DX11::ChunkKey::TileMapRenderer::NAME, CreateComponent<DX11::TileMapRenderer>);
}

/// @brief Registers graphics resource constructors exported by this module.
/// @param entries Receives one factory per graphics resource pack key.
FT_EXPORT void SetResourceFactory(Common::FTDS::HashMap<Common::FTDS::String, ResourceFactoryEntry>& entries) noexcept
{
	entries.Insert(DX11::FTSpriteAnimation::GetName(), CreateRegisteredResource<DX11::FTSpriteAnimation>);
	entries.Insert(DX11::FTSpineAnimation::GetName(), CreateRegisteredResource<DX11::FTSpineAnimation>);
	entries.Insert(DX11::FTMeshGroup::GetName(), CreateRegisteredResource<DX11::FTMeshGroup>);
	entries.Insert(DX11::FTVertexShader::GetName(), CreateRegisteredResource<DX11::FTVertexShader>);
	entries.Insert(DX11::FTGeometryShader::GetName(), CreateRegisteredResource<DX11::FTGeometryShader>);
	entries.Insert(DX11::FTPixelShader::GetName(), CreateRegisteredResource<DX11::FTPixelShader>);
	entries.Insert(DX11::FTSprite::GetName(), CreateRegisteredResource<DX11::FTSprite>);
	entries.Insert(DX11::FTTileMap::GetName(), CreateRegisteredResource<DX11::FTTileMap>);
	entries.Insert(DX11::ChunkKey::StandardMat::STANDARD_MAT, CreateStandardMaterial);
	entries.Insert(DX11::ChunkKey::SpriteAnimMat::SPRITE_ANIM_MAT, CreateSpriteAnimMaterial);
	entries.Insert(DX11::DX11PSO::GetName(), CreateUnloadedPSO);
}

extern "C"
{
	/// @brief Allocates the plugin implementation exported by this module.
	/// @param name Name used to identify the requested object or interface.
	/// @return Created plugin instance or resource.
	DX11_API Core::IPlugin* CreatePlugin(const char* name)
	{
		return DBG_NEW DX11::DX11Plugin(name);
	}

	/// @brief Constructs the requested component type for an actor.
	/// @param plugin Plugin supplying component or lifecycle services.
	/// @param actor Actor participating in this operation.
	/// @param name Name used to identify the requested object or interface.
	/// @return Created component instance or resource.
	DX11_API Common::IComponent* CreateComponent(Common::IPlugin* plugin, Common::IActor* actor, Common::FTDS::String& name)
	{
		(void)plugin;
		Common::FTDS::HashMap<Common::FTDS::String, ComponentFactoryEntry> entries(32);
		SetComponentFactory(entries);
		Common::FTDS::Record<Common::FTDS::String, ComponentFactoryEntry>* record = entries.At(name);
		if (!record || !record->Value())
			return nullptr;
		return record->Value()(actor);
	}
}

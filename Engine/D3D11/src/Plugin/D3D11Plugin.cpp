#include "Manager/AnimationManager.h"
#include "Manager/DebugShapes.h"
#include <cstring>
#include <stdexcept>
#include "Plugin/IPlugin.h"
#include "Factory/IGraphicsFactory.h"
#include "Factory/IComponentFactory.h"
#include "FTDS/Static/HashMap.h"
#include "Factory/IInputSysFactory.h"
#include "Plugin/D3D11Exports.h"

#include "Actor/IActor.h"
#include "Actor/ActorData.h"
#include "EventSystem/EventFunctions.h"
#include "InputSystem/D3D11InputDevice.h"
#include "Renderer/D3D11Renderer.h"
#include "Renderer/D3D11Window.h"
#include "Renderer/Camera.h"
#include "FTDS/Dynamic/DynamicArray.h"
#include "Renderer/FTRectArea.h"
#include "FileSystem/FileTypes.h"
#include "FileSystem/FileIOHelper.h"
#include "Manager/SceneManager.h"
#include "Manager/ResourceManager.h"
#include "Plugin/PluginKey.h"
#include "FileSystem/DLLPath.h"

#include "Component/D3D11Component.h"
#include "Core/FTCore.h"
#include "Manager/PluginManager.h"
#include "Manager/DirectoryHelper.h"

#ifdef FOXTROT_EDITOR
	#include "Plugin/IEditorResourceService.h"
	#include "ResourceSystem/SupportedResources.h"
#endif // FOXTROT_EDITOR

namespace D3D11
{
	namespace ChunkKey
	{
		namespace Plugin
		{
			constexpr const char* D3D11 = "FoxtrotD3D11";
		}
	} // namespace ChunkKey

#ifdef FOXTROT_EDITOR
	class D3D11EditorResourceService final :
		public Core::IEditorResourceService
	{
	public:
		bool LoadDefaultResources(const char* projDirectory, Graphics::IRenderer* renderer) noexcept override
		{
			if (renderer)
				mRenderer = renderer;
			if (!projDirectory || !*projDirectory)
				return false;

			// Contract: renderer must have been created by D3D11.
			auto* d3dRenderer =
				static_cast<D3D11::D3D11Renderer*>(renderer);

			try
			{
				Common::FTDS::String directory(projDirectory);
				D3D11::ResourceManager::GetInstance()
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
			Graphics::IRenderer* renderer) noexcept override
		{
			if (renderer)
				mRenderer = renderer;
			if (!assetDirectory || !*assetDirectory)
				return false;

			// Contract: renderer must have been created by D3D11.
			auto* d3dRenderer =
				static_cast<D3D11::D3D11Renderer*>(renderer);

			try
			{
				Common::FTDS::String directory(assetDirectory);
				D3D11::ResourceManager::GetInstance()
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
			D3D11::ResourceManager::GetInstance()->EditorUIUpdate();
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
			HMODULE			 module	   = GetModuleHandleA(Common::DLLPath::D3D11);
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
		Graphics::IRenderer* mRenderer = nullptr;
	};

#endif

	class D3D11Plugin :
		public Core::IPlugin,
		public Core::IGraphicsFactory,
		public Core::IInputSysFactory
	{
	public:
		const char* GetName() override { return "FoxtrotD3D11"; }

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
				return static_cast<Core::IInputSysFactory*>(this);
			if (std::strcmp(name, "InputDevice") == 0)
			{
				if (mInputDevices && 0 < mInputDevices->GetSize())
					return static_cast<InputSystem::IInputDevice*>(mInputDevices->At(0));
				return nullptr;
			}
			if (std::strcmp(name, Graphics::GAME_CAMERA_INTERFACE) == 0)
				return static_cast<Graphics::ICamera*>(mCamera);
			if (std::strcmp(name, Graphics::RENDERER_INTERFACE) == 0)
				return static_cast<Graphics::IRenderer*>(mRenderer);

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
		virtual Graphics::IWindow* CreateAppWindow(
			const char*		   title,
			unsigned int	   width,
			unsigned int	   height,
			D3D11::FTRectArea* renderArea) override;

		/// @brief Creates a native application window with the requested client dimensions and render area.
		/// @param title Window title or dialog caption.
		/// @param width Width of the window, texture, or geometry.
		/// @param height Height of the window, texture, or geometry.
		/// @param rndArea Area used for rendering.
		/// @param wndProc Window procedure receiving native messages.
		/// @param wndProcParams Opaque context forwarded to the window procedure.
		/// @return Borrowed pointer to the subsystem retained by this plugin.
		/// @note The plugin manages the returned object's lifetime.
		virtual Graphics::IWindow* CreateAppWindow(
			const char*		   title,
			unsigned int	   width,
			unsigned int	   height,
			D3D11::FTRectArea* rndArea,
			WNDPROC			   wndProc,
			void*			   wndProcParams) override;

		/// @brief Creates the graphics renderer associated with the application window.
		/// @param window Window used by the operation.
		/// @return Borrowed pointer to the subsystem retained by this plugin.
		/// @note The plugin manages the returned object's lifetime.
		virtual Graphics::IRenderer* CreateRenderer(Graphics::IWindow* window) override;
		/// @brief Creates a camera instance for scene rendering.
		/// @return Borrowed pointer to the subsystem retained by this plugin.
		/// @note The plugin manages the returned object's lifetime.
		virtual Graphics::ICamera* CreateCamera() override;
		/// @brief Creates the native input device used by the engine.
		/// @return Borrowed pointer to the subsystem retained by this plugin.
		/// @note The plugin manages the returned object's lifetime.
		virtual InputSystem::IInputDevice* CreateInputDevice() override;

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
		void		 InitializeManagers(D3D11Renderer* renderer);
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
		D3D11Plugin(const char* name);
		/// @brief Releases the resources managed by this instance during destruction.
		~D3D11Plugin() override;

		/// @brief Returns the plugin instance created by the module factory.
		/// @return Borrowed plugin pointer, or nullptr before the module is created.
		static D3D11Plugin* GetInstance();

	protected:
		/// @brief Restores plugin manager state from the chunk stream.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		virtual void LoadManagerData(std::ifstream& ifs) override;
		/// @brief Restores plugin resource state from the chunk stream.
		/// @param ifs Input stream positioned at the expected data; reading advances its position.
		virtual void LoadResourceData(std::ifstream& ifs) override;

	private:
		Common::FTDS::DynamicArray<D3D11::D3D11InputDevice*>* mInputDevices;
		D3D11::D3D11Renderer*								  mRenderer;
		Common::FTDS::DynamicArray<D3D11::D3D11Window*>*	  mWindows;
		D3D11::Camera*										  mCamera;
		bool												  mFrameOpen = false;

		Common::FTDS::DynamicArray<Common::IComponent*>* mRegisteredComps;
#ifdef FOXTROT_EDITOR
		D3D11::D3D11EditorResourceService* mEditorResources = nullptr;
#endif

		void ReleaseOwnedResources();

		bool				mResourcesReleased = false;
		static D3D11Plugin* mInstance;
	};

	D3D11Plugin* D3D11Plugin::mInstance = nullptr;

	/// @brief Creates a camera instance for scene rendering.
	/// @return Borrowed pointer to the subsystem retained by this plugin.
	/// @note The plugin manages the returned object's lifetime.
	Graphics::ICamera* D3D11Plugin::CreateCamera()
	{
		mCamera = DBG_NEW D3D11::Camera;
		return mCamera;
	}

	/// @brief Creates the native input device used by the engine.
	/// @return Borrowed pointer to the subsystem retained by this plugin.
	/// @note The plugin manages the returned object's lifetime.
	InputSystem::IInputDevice* D3D11Plugin::CreateInputDevice()
	{
		D3D11::D3D11InputDevice* device = DBG_NEW D3D11::D3D11InputDevice;
		mInputDevices->PushBack(device);
		return device;
	}

	/// @brief Creates the graphics renderer associated with the application window.
	/// @param window Window used by the operation.
	/// @return Borrowed pointer to the subsystem retained by this plugin.
	/// @note The plugin manages the returned object's lifetime.
	Graphics::IRenderer* D3D11Plugin::CreateRenderer(Graphics::IWindow* window)
	{
		D3D11::D3D11Renderer* renderer = DBG_NEW D3D11::D3D11Renderer(window);
		mRenderer					   = renderer;
		InitializeManagers(renderer);
		return renderer;
	}

	/// @brief Registers a component for plugin-managed lifecycle processing.
	/// @param comp Component instance associated with the actor or plugin.
	void D3D11Plugin::RegisterComponent(Common::IComponent* comp)
	{
		if (auto* backend = dynamic_cast<D3D11::D3D11Component*>(comp))
			mRegisteredComps->PushBack(backend);
	}

	void D3D11Plugin::UnregisterComponent(Common::IComponent* comp)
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
		if (D3D11Plugin* plugin = D3D11Plugin::GetInstance())
			plugin->RegisterComponent(comp);
	}

	/// @brief Removes a component from plugin-managed lifecycle processing.
	void UnregisterOwnedComponent(Common::IComponent* comp)
	{
		if (D3D11Plugin* plugin = D3D11Plugin::GetInstance())
			plugin->UnregisterComponent(comp);
	}

	/// @brief Drops registered component pointers without deleting the components.
	void D3D11Plugin::ClearRegisteredComponents()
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
	Graphics::IWindow* D3D11Plugin::CreateAppWindow(const char* title, unsigned int width, unsigned int height, D3D11::FTRectArea* rndArea)
	{
		D3D11::D3D11Window* window = DBG_NEW D3D11::D3D11Window(title, width, height, rndArea);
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
	Graphics::IWindow* D3D11Plugin::CreateAppWindow(const char* title, unsigned int width, unsigned int height, D3D11::FTRectArea* rndArea, WNDPROC wndProc, void* wndProcParams)
	{
		D3D11::D3D11Window* window =
			DBG_NEW			D3D11::D3D11Window(title, width, height, rndArea, wndProc, static_cast<D3D11::WNDPROC_Params*>(wndProcParams));
		mWindows->PushBack(window);
		return window;
	}

	/// @brief Initializes the services and state required before this object's runtime lifecycle begins.
	void D3D11Plugin::Initialize()
	{
#ifndef FOXTROT_EDITOR
		if (mWindows->GetSize() == 0)
		{
			D3D11::FTRectArea* area = DBG_NEW D3D11::FTRectArea(0.f, 0.f, 1280.f, 720.f);
			CreateAppWindow("Foxtrot", 1280, 720, area);
			if (0 < mWindows->GetSize())
			{
				CreateRenderer(mWindows->At(0));
				if (mWindows->At(0))
					mWindows->At(0)->Initialize(SW_SHOW);
			}
			mCamera = static_cast<D3D11::Camera*>(CreateCamera());
			mCamera->Initialize(mWindows->At(0), 64, 1.8f);
			CreateInputDevice();
		}
#else
		if (!mEditorResources)
			mEditorResources = DBG_NEW D3D11EditorResourceService;
#endif
	}

	void D3D11Plugin::InitializeManagers(D3D11Renderer* renderer)
	{
		DebugShapes::GetInstance()->Initialize(renderer);
		AnimationManager::GetInstance()->Initialize(renderer);
	}

	/// @brief Calls Initialize on every component registered to this plugin.
	void D3D11Plugin::InitializeComponents()
	{
		for (auto iter = mRegisteredComps->Begin(); iter != mRegisteredComps->End(); ++iter)
		{
			if (!*iter)
				continue;
			(*iter)->Initialize();
		}
	}

	/// @brief Updates the up used by subsequent operations.
	void D3D11Plugin::Setup()
	{
		for (auto iter = mRegisteredComps->Begin(); iter != mRegisteredComps->End(); ++iter)
		{
			if (!*iter)
				continue;
			(*iter)->Setup();
		}
	}

	/// @brief Dispatches input for the current frame to the relevant engine objects.
	void D3D11Plugin::ProcessInput()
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
	void D3D11Plugin::Update(float deltaTime)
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
	void D3D11Plugin::LateUpdate(float deltaTime)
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
	void D3D11Plugin::Render()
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
	void D3D11Plugin::ProcessEvent()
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
	void D3D11Plugin::SaveProperties(std::ofstream& ofs)
	{
		// Common::FTDS::String dataPath = D3D11::PluginKey::D3D11;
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
		//		FARPROC			proc = GetProcAddress(mod, D3D11::PluginKey::SAVE_PROPERTIES);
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
	void D3D11Plugin::LoadProperties(std::ifstream& ifs)
	{
		LoadManagerData(ifs);
		LoadResourceData(ifs);
	}

	/// @brief Provides an empty lifecycle or extension hook for this implementation.
	void D3D11Plugin::ReleaseOwnedResources()
	{
		if (mResourcesReleased)
			return;
		mResourcesReleased = true;

#ifdef FOXTROT_EDITOR
		delete mEditorResources;
		mEditorResources = nullptr;
#endif
		D3D11::ResourceManager::Destroy();
		D3D11::AnimationManager::Destroy();
		D3D11::DebugShapes::Destroy();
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
	}

	void D3D11Plugin::ShutDown()
	{
		ReleaseOwnedResources();
	}

	/// @brief Returns the plugin instance created by the module factory.
	/// @return Borrowed plugin pointer, or nullptr before the module is created.
	D3D11Plugin* D3D11Plugin::GetInstance()
	{
		return mInstance;
	}

	/// @brief Initializes the Direct3D plugin's component and graphics service state.
	/// @param name Name used to identify the requested object or interface.
	/// @note Initializes the :D3D11Plugin base or delegates to its constructor.
	D3D11Plugin::D3D11Plugin(const char* name)
		: mRegisteredComps(DBG_NEW Common::FTDS::DynamicArray<Common::IComponent*>)
		, mInputDevices(DBG_NEW Common::FTDS::DynamicArray<D3D11::D3D11InputDevice*>)
		, mRenderer(nullptr)
		, mWindows(DBG_NEW Common::FTDS::DynamicArray<D3D11::D3D11Window*>)
		, mCamera(nullptr)
	{
		(void)name;
		mInstance = this;
		// FTRectArea* area = DBG_NEW FTRectArea(0.f, 0.f, 500.f, 500.f);
		// CreateD3D11Window("Hello!", 500, 500, area);
		// CreateInputDevice();
	}

	/// @brief Releases the resources managed by this instance during destruction.
	D3D11Plugin::~D3D11Plugin()
	{
		if (mInstance == this)
			mInstance = nullptr;
		ReleaseOwnedResources();
	}

	/// @brief Restores plugin manager state from the chunk stream.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	void D3D11Plugin::LoadManagerData(std::ifstream& ifs)
	{
		mCamera->LoadProperties(ifs);
	}

	/// @brief Restores plugin resource state from the chunk stream.
	/// @param ifs Input stream positioned at the expected data; reading advances its position.
	void D3D11Plugin::LoadResourceData(std::ifstream& ifs)
	{
		D3D11::ResourceManager::GetInstance()->LoadDefaultResources(Core::DirectoryHelper::GetInstance()->GetProjectPath(), mRenderer);
		D3D11::ResourceManager::GetInstance()->LoadResourcesFromChunk(ifs, mRenderer);
	}
} // namespace D3D11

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
#include "ResourceSystem/D3D11PSO.h"
#include "Debugging/DebugMemAlloc.h"

namespace
{
	template <typename Component>
	Common::IComponent* CreateComponent(Common::IActor* actor)
	{
		Common::IComponent* comp = CreateRegisteredComponent<Component>(actor);
		if (!comp)
			return nullptr;
		D3D11::D3D11Plugin* plugin = D3D11::D3D11Plugin::GetInstance();
		if (plugin)
			plugin->RegisterComponent(comp);
		return comp;
	}

	Common::IResource* CreateStandardMaterial(Common::FTResourceDef& resDef, void* renderer)
	{
		if (!renderer)
			return nullptr;
		return DBG_NEW D3D11::StandardMaterial(resDef, static_cast<D3D11::D3D11Renderer*>(renderer));
	}

	Common::IResource* CreateSpriteAnimMaterial(Common::FTResourceDef& resDef, void* renderer)
	{
		if (!renderer)
			return nullptr;
		return DBG_NEW D3D11::SpriteAnimMat(resDef, static_cast<D3D11::D3D11Renderer*>(renderer));
	}

	Common::IResource* CreateUnloadedPSO(Common::FTResourceDef&, void*)
	{
		return nullptr;
	}
}

FT_EXPORT void SetComponentFactory(Common::FTDS::HashMap<Common::FTDS::String, ComponentFactoryEntry>& entries) noexcept
{
	entries.Insert(D3D11::ChunkKey::Animator::NAME, CreateComponent<D3D11::Animator>);
	entries.Insert(D3D11::ChunkKey::MeshRenderer::NAME, CreateComponent<D3D11::MeshRenderer>);
	entries.Insert(D3D11::ChunkKey::SpineAnimator::NAME, CreateComponent<D3D11::SpineAnimator>);
	entries.Insert(D3D11::ChunkKey::SpriteRenderer::NAME, CreateComponent<D3D11::SpriteRenderer>);
	entries.Insert(D3D11::ChunkKey::TileMapRenderer::NAME, CreateComponent<D3D11::TileMapRenderer>);
}

/// @brief Registers graphics resource constructors exported by this module.
/// @param entries Receives one factory per graphics resource pack key.
FT_EXPORT void SetResourceFactory(Common::FTDS::HashMap<Common::FTDS::String, ResourceFactoryEntry>& entries) noexcept
{
	entries.Insert(D3D11::FTSpriteAnimation::GetName(), CreateRegisteredResource<D3D11::FTSpriteAnimation>);
	entries.Insert(D3D11::FTSpineAnimation::GetName(), CreateRegisteredResource<D3D11::FTSpineAnimation>);
	entries.Insert(D3D11::FTMeshGroup::GetName(), CreateRegisteredResource<D3D11::FTMeshGroup>);
	entries.Insert(D3D11::FTVertexShader::GetName(), CreateRegisteredResource<D3D11::FTVertexShader>);
	entries.Insert(D3D11::FTGeometryShader::GetName(), CreateRegisteredResource<D3D11::FTGeometryShader>);
	entries.Insert(D3D11::FTPixelShader::GetName(), CreateRegisteredResource<D3D11::FTPixelShader>);
	entries.Insert(D3D11::FTSprite::GetName(), CreateRegisteredResource<D3D11::FTSprite>);
	entries.Insert(D3D11::FTTileMap::GetName(), CreateRegisteredResource<D3D11::FTTileMap>);
	entries.Insert(D3D11::ChunkKey::StandardMat::STANDARD_MAT, CreateStandardMaterial);
	entries.Insert(D3D11::ChunkKey::SpriteAnimMat::SPRITE_ANIM_MAT, CreateSpriteAnimMaterial);
	entries.Insert(D3D11::D3D11PSO::GetName(), CreateUnloadedPSO);
}

extern "C"
{
	/// @brief Allocates the plugin implementation exported by this module.
	/// @param name Name used to identify the requested object or interface.
	/// @return Created plugin instance or resource.
	D3D11_API Core::IPlugin* CreatePlugin(const char* name)
	{
		return DBG_NEW D3D11::D3D11Plugin(name);
	}

	/// @brief Constructs the requested component type for an actor.
	/// @param plugin Plugin supplying component or lifecycle services.
	/// @param actor Actor participating in this operation.
	/// @param name Name used to identify the requested object or interface.
	/// @return Created component instance or resource.
	D3D11_API Common::IComponent* CreateComponent(Common::IPlugin* plugin, Common::IActor* actor, Common::FTDS::String& name)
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

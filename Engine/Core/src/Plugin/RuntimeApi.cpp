/*
 * Project: Foxtrot Engine
 * Author: Unattributed
 * Last Updated: 2026-12-29T12:54:04.3072638+09:00
 */
#include "Foxtrot/Runtime/RuntimeApi.h"

#include <vector>
#include <algorithm>
#include <cstring>
#include <exception>
#include <fstream>

#include "FileSystem/FileIOHelper.h"

#include "Manager/ResourceManager.h"
#include "Foxtrot/Runtime/GameServices.h"
#include "Plugin/GameSystems.h"
#include "Foxtrot/Core/CoreApi.h"
#include "Core/FTCore.h"
#include "Manager/PluginManager.h"
#include "Manager/SceneManager.h"
#include "Scene/Scene.h"
#ifdef FOXTROT_EDITOR
	#include "Plugin/CoreEditorResourceService.h"
#endif // FOXTROT_EDITOR

namespace
{
	struct System
	{
		uint64_t			Token;
		Foxtrot::SystemTick Tick;
		void*				Context;
	};

	std::vector<System>* gSystems = nullptr;

	std::vector<System>& Systems()
	{
		if (!gSystems)
			gSystems = DBG_NEW std::vector<System>();
		return *gSystems;
	}

	void ReleaseSystems() noexcept
	{
		delete gSystems;
		gSystems = nullptr;
	}
	// DynamicArray::Clear destroys String slots; Array::Clear would leak heap-backed FTDS strings.
	Common::FTDS::DynamicArray<Common::FTDS::String> dLLList;
	uint64_t			  nextToken = 1;
	bool				  ticking	= false;
	constexpr const char* DLL_LIST	= ".\\DLL List.ftconfig";

	/// @brief Registers a callback and context for game-system updates.
	/// @param tick Callback invoked once per game-system update.
	/// @param context Context associated with this operation.
	/// @param token Registration token identifying a game system.
	/// @return Status indicating whether the operation completed successfully.
	/// @note Main-thread-only; unregister callbacks before unloading their owning module.
	Foxtrot::Status FT_CALL RegisterSystem(Foxtrot::SystemTick tick, void* context, uint64_t* token) noexcept
	{
		if (!tick || !token)
			return Foxtrot::Status::InvalidArgument;
		if (ticking)
			return Foxtrot::Status::Busy;
		try
		{
			Systems().push_back({ nextToken, tick, context });
			*token = nextToken++;
			return Foxtrot::Status::Ok;
		}
		catch (...)
		{
			return Foxtrot::Status::Failed;
		}
	}

	/// @brief Removes a previously registered game-system callback.
	/// @param token Registration token identifying a game system.
	/// @return Status indicating whether the operation completed successfully.
	/// @note Main-thread-only; unregister callbacks before unloading their owning module.
	Foxtrot::Status FT_CALL UnregisterSystem(uint64_t token) noexcept
	{
		if (ticking)
			return Foxtrot::Status::Busy;
		if (!gSystems)
			return Foxtrot::Status::InvalidArgument;
		auto it = std::find_if(gSystems->begin(), gSystems->end(), [token](const auto& s) { return s.Token == token; });
		if (it == gSystems->end())
			return Foxtrot::Status::InvalidArgument;
		gSystems->erase(it);
		return Foxtrot::Status::Ok;
	}

	/// @brief Requests termination of the active runtime loop.
	void FT_CALL		  RequestExit() noexcept { Core::FTCore::GetInstance()->SetIsRunning(false); }
	Foxtrot::GameServices gameServices{ sizeof(Foxtrot::GameServices), RegisterSystem, UnregisterSystem, RequestExit };
	bool				  comInitialized = false;
	bool				  initialized	 = false;
	bool				  stopped		 = false;
#ifndef FOXTROT_EDITOR
	bool                  startupPending = false;
#endif
#ifdef FOXTROT_EDITOR
	Common::IPlugin* corePlugin = nullptr;
#endif // FOXTROT_EDITOR

	void FT_CALL GetDLLList(Common::FTDS::DynamicArray<Common::FTDS::String>& list)
	{
		std::ifstream dllList = std::ifstream(DLL_LIST);
		if (!dllList.good())
		{
			list.ReleaseStorageForShutdown();
			return;
		}
		const Common::FileIOHelper::BufferedLoadScope loadScope(dllList);
		Common::FTDS::String pack("DLL List");
		size_t count = Common::FileIOHelper::BeginDataPackLoad(dllList, pack).first;
		list.ReleaseStorageForShutdown();

		Common::FTDS::String dll;
		Common::FTDS::String key("DLL");
		for (size_t i = 0; i < count; ++i)
		{
			Common::FileIOHelper::LoadBasicString(dllList, key, dll);
			list.PushBack(dll);
			dll.Clear();
		}
	}

	/// @brief Initializes the services and state required before this object's runtime lifecycle begins.
	/// @note Unnamed parameter (void*): reserved by this interface or unused by this implementation.
	/// @note Unnamed parameter (const Foxtrot::HostServices*): reserved by this interface or unused by this implementation.
	/// @return Status indicating whether the operation completed successfully.
	Foxtrot::Status FT_CALL Initialize(void*, const Foxtrot::HostServices*) noexcept
	{
		try
		{
			initialized	  = true;
			stopped		  = false;
			const auto hr = CoInitializeEx(nullptr, COINIT_MULTITHREADED);
			if (FAILED(hr))
				return Foxtrot::Status::Failed;
			comInitialized = true;

			if (!Core::FTCore::GetInstance()->Initialize())
				return Foxtrot::Status::Failed;
#ifndef FOXTROT_EDITOR
			startupPending = true;
#endif
#ifdef FOXTROT_EDITOR
			corePlugin = Core::CreateCorePlugin();
			Core::PluginManager::GetInstance()->Attach("Core", corePlugin);
			corePlugin->Initialize();
			corePlugin->Setup();
#endif // FOXTROT_EDITOR
			FtLog("EngineRuntime initialized");
			return Foxtrot::Status::Ok;
		}
		catch (const std::exception& e)
		{
			FtLog(e.what());
			return Foxtrot::Status::Failed;
		}
		catch (...)
		{
			return Foxtrot::Status::Failed;
		}
	}

	/// @brief Stops animation playback.
	void FT_CALL Stop() noexcept
	{
		if (!initialized || stopped)
			return;
		stopped = true;
		try
		{
			auto scene = Core::SceneManager::GetInstance()->GetCurrentScene();
			if (scene)
				scene->DeleteAll();
			Core::ResourceManager::GetInstance()->ReleaseWorldResources();
			Core::FTCore::GetInstance()->SetIsRunning(false);
		}
		catch (...)
		{
			FtLog("World shutdown failed");
		}
	}

	/// @brief Releases initialized services and resources during shutdown.
	/// @note Unnamed parameter (void*): reserved by this interface or unused by this implementation.
	void FT_CALL Shutdown(void*) noexcept
	{
		if (!initialized)
			return;
		Stop();
		try
		{
			Core::FTCore::GetInstance()->ShutDown();
		}
		catch (...)
		{
			FtLog("Runtime shutdown failed");
		}
#ifdef FOXTROT_EDITOR
		delete corePlugin;
		corePlugin = nullptr;
#endif // FOXTROT_EDITOR
		ReleaseSystems();
		dLLList.ReleaseStorageForShutdown();
		if (comInitialized)
		{
			CoUninitialize();
			comInitialized = false;
		}
		initialized = false;
	}

	/// @brief Releases the managed instance or schedules the specified actor for destruction.
	/// @note Unnamed parameter (void*): reserved by this interface or unused by this implementation.
	void FT_CALL Destroy(void*) noexcept
	{
		try
		{
			if (initialized)
				Shutdown(nullptr);
			else if (Core::FTCore::GetInstance())
				Core::FTCore::GetInstance()->ShutDown();
		}
		catch (...)
		{
			FtLog("Runtime destroy failed during service shutdown");
		}
		Core::FTCore::Destroy();
		Core::PluginManager::TearDownRegistry();
		ReleaseSystems();
		dLLList.ReleaseStorageForShutdown();
		initialized		= false;
		stopped			= false;
		comInitialized	= false;
	}

	/// @brief Associates the supplied implementation with the owning host or registry.
	/// @param name Name used to identify the requested object or interface.
	/// @param plugin Plugin supplying component or lifecycle services.
	/// @return Status indicating whether the operation completed successfully.
	Foxtrot::Status FT_CALL Attach(const char* name, void* plugin) noexcept
	{
		if (!name || !plugin)
			return Foxtrot::Status::InvalidArgument;
		try
		{
			Core::PluginManager::GetInstance()->Attach(name, static_cast<Common::IPlugin*>(plugin));
			return Foxtrot::Status::Ok;
		}
		catch (...)
		{
			return Foxtrot::Status::Failed;
		}
	}

	/// @brief Removes a plugin from the runtime registry without deleting it.
	/// @param name Name used when the plugin was attached.
	/// @return Status indicating whether the operation completed successfully.
	Foxtrot::Status FT_CALL Detach(const char* name) noexcept
	{
		if (!name)
			return Foxtrot::Status::InvalidArgument;
		try
		{
			Core::PluginManager::GetInstance()->Detach(name);
			return Foxtrot::Status::Ok;
		}
		catch (...)
		{
			return Foxtrot::Status::Failed;
		}
	}

	/// @brief Executes the requested runtime session.
	/// @param maxFrames Maximum number of frames to run.
	/// @return Status indicating whether the operation completed successfully.
	Foxtrot::Status FT_CALL Run(uint32_t maxFrames) noexcept
	{
		try
		{
#ifndef FOXTROT_EDITOR
			// SceneManager already owns an empty scene at initialization. Wait until
			// the host has attached the script factories before loading the first chunk.
			if (startupPending)
			{
				startupPending = false;
				auto* scenes = Core::SceneManager::GetInstance();
				if (!scenes->ChunkList()->IsEmpty() && scenes->GetCurrentScene()->Actors()->IsEmpty())
				{
					scenes->SwitchScene(0);
					Core::PluginManager::GetInstance()->InitializeComponents();
					Core::PluginManager::GetInstance()->Setup();
					FtLog("Loaded startup chunk");
				}
			}
#endif
			Core::FTCore::GetInstance()->RunFrames(maxFrames);
			return Foxtrot::Status::Ok;
		}
		catch (const std::exception& e)
		{
			FtLog(e.what());
			return Foxtrot::Status::Failed;
		}
		catch (...)
		{
			FtLog("Frame failed");
			return Foxtrot::Status::Failed;
		}
	}

	/*=====================================
	======= RuntimeControl Instance =======
	=====================================*/

	// This will be accessed through func "Query"
	Foxtrot::RuntimeControl control{ Attach, Run, Stop, Detach };

	/// @brief Returns the named module service supported by this ABI adapter.
	/// @note Unnamed parameter (void*): reserved by this interface or unused by this implementation.
	/// @param name Name used to identify the requested object or interface.
	/// @return Borrowed interface pointer, or nullptr when the interface is unsupported.
	void* FT_CALL Query(void*, const char* name) noexcept
	{
		if (!name)
			return nullptr;
		if (std::strcmp(name, "GameServices") == 0)
			return &gameServices;
		if (std::strcmp(name, "DLLList") == 0)
		{
			dLLList.ReleaseStorageForShutdown();
			GetDLLList(dLLList);
			return &dLLList;
		}
		return std::strcmp(name, "RuntimeControl") == 0 ? &control : nullptr;
	}
} // namespace

/// @brief Validates the requested ABI and publishes this module's lifecycle and service descriptor.
/// @param abi abi used by this operation.
/// @param bytes Size of the allocation or ABI output buffer in bytes.
/// @param out Receives the operation's output.
/// @return ABI status indicating success or the reason the descriptor could not be produced.
FT_EXPORT Foxtrot::Status FT_CALL FtGetRuntimeModuleAPI(uint32_t abi, uint32_t bytes, Foxtrot::ModuleAPI* out) noexcept
{
	if (!out || bytes != sizeof(*out) || abi != Foxtrot::ModuleAbi)
		return Foxtrot::Status::AbiMismatch;
	*out = { sizeof(*out), Foxtrot::ModuleAbi, Foxtrot::BuildAbi, sizeof(void*), "EngineRuntime", nullptr, Initialize, Shutdown, Destroy, Query };
	return Foxtrot::Status::Ok;
}

/// @brief Dispatches the frame time step to registered game systems.
/// @param dt Elapsed frame time in seconds.
/// @note Main-thread-only; unregister callbacks before unloading their owning module.
void Foxtrot::UpdateGameSystems(float dt) noexcept
{
	if (!gSystems)
		return;
	ticking = true;
	for (const auto& system : *gSystems)
		system.Tick(system.Context, dt);
	ticking = false;
}

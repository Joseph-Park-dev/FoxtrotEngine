#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <fstream>
#include <vector>
#include <Shlwapi.h>

#include "ModuleHost.h"
#include "Foxtrot/Runtime/RuntimeApi.h"
#include "FileSystem/DLLPath.h"
#include "FTDS/Static/Array.h"
#include "FTDS/Static/FTString.h"
#include "Debugging/DebugMemAlloc.h"

namespace
{
	ModuleHost* gModules = nullptr;

#ifdef _DEBUG
	_CrtMemState gSessionMemCheckpoint{};
	bool		 gSessionMemCheckpointValid = false;
	// Leak triage: set to a {nnn} id from the latest dump (0 = off). Ids shift each run; early ids often hit ModuleHost/STL init.
	constexpr long gCrtBreakAllocId = 20092;
#endif

	/// @brief Enables CRT allocation tracking and routes leak reports to the debugger Output window.
	void InitializeDebugMemoryLeakDetection() noexcept
	{
#ifdef _DEBUG
		int crtFlags = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG);
		crtFlags |= _CRTDBG_ALLOC_MEM_DF;
		_CrtSetDbgFlag(crtFlags);

		_CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_DEBUG);
		_CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_DEBUG);
		_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_DEBUG);

		if (0 < gCrtBreakAllocId)
			_CrtSetBreakAlloc(gCrtBreakAllocId);
#endif
	}

	/// @brief Writes unfreed DBG_NEW allocations to the Output window when the process shuts down.
	void ReportMemoryLeaksOnShutdown() noexcept
	{
#ifdef _DEBUG
		// Mirror leak blocks to stderr so shell/CI smoke runs can capture sites (Output window still gets DEBUG mode).
		_CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_DEBUG | _CRTDBG_MODE_FILE);
		_CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);
		if (gSessionMemCheckpointValid)
			_CrtMemDumpAllObjectsSince(&gSessionMemCheckpoint);
		else
			_CrtDumpMemoryLeaks();
#endif
	}

	/// @brief Unloads one plugin DLL owned by the active module host.
	/// @param name Module name required by the host's ABI validation.
	/// @return Status reported by the host unload.
	Foxtrot::Status FT_CALL UnloadHostedPlugin(const char* name) noexcept
	{
		if (!gModules || !name)
			return Foxtrot::Status::InvalidArgument;
		try
		{
			return gModules->Unload(name);
		}
		catch (...)
		{
			return Foxtrot::Status::Failed;
		}
	}

	/// @brief Unloads and loads one plugin DLL owned by the active module host.
	/// @param name Module name required by the host's ABI validation.
	/// @return Status reported by the host reload.
	Foxtrot::Status FT_CALL ReloadHostedPlugin(const char* name) noexcept
	{
		if (!gModules || !name)
			return Foxtrot::Status::InvalidArgument;
		try
		{
			return gModules->Reload(name);
		}
		catch (...)
		{
			return Foxtrot::Status::Failed;
		}
	}

	/// @brief Unloads and loads one plugin DLL from a specific filesystem path.
	/// @param name Module name required by the host's ABI validation.
	/// @param filePath Absolute path of the replacement DLL.
	/// @return Status reported by the host reload.
	Foxtrot::Status FT_CALL ReloadHostedPluginFromFile(const char* name, const wchar_t* filePath) noexcept
	{
		if (!gModules || !name || !filePath || !filePath[0])
			return Foxtrot::Status::InvalidArgument;
		try
		{
			return gModules->Reload(name, filePath);
		}
		catch (...)
		{
			return Foxtrot::Status::Failed;
		}
	}

	/// @brief Loads the requested modules, executes a session, and shuts them down in dependency order.
	/// @param frames Frame count or animation frame descriptions.
	/// @param editor Whether to load and run editor services.
	/// @param failAfterRuntime Whether to exercise cleanup after runtime initialization.
	/// @return Zero on success, or a nonzero failure status.
	/// @throws std::runtime_error If the operation encounters the failure condition checked by this implementation.
	int RunSession(uint32_t frames, bool editor, bool failAfterRuntime)
	{
#ifdef _DEBUG
		_CrtMemCheckpoint(&gSessionMemCheckpoint);
		gSessionMemCheckpointValid = true;
#endif
		ModuleHost modules;
		gModules = &modules;
		struct ClearHost
		{
			~ClearHost() { gModules = nullptr; }
		} clearHost;

		// Loading Core Module.
		modules.Load(L"Core.dll", "Core");

		// Loading EngineRuntime Module.
		const Foxtrot::ModuleAPI* runtime = modules.Load(L"EngineRuntime.dll", "EngineRuntime");
		using SetReloader				  = void(FT_CALL*)(Foxtrot::Status(FT_CALL*)(const char*) noexcept) noexcept;
		auto setReloader				  = reinterpret_cast<SetReloader>(GetProcAddress(GetModuleHandleW(L"EngineRuntime.dll"), "SetPluginReloader"));
		if (!setReloader)
			throw std::runtime_error("Plugin reload entry point missing");
		setReloader(&ReloadHostedPlugin);
		using SetPathReloader = void(FT_CALL*)(Foxtrot::Status(FT_CALL*)(const char*, const wchar_t*) noexcept) noexcept;
		auto setPathReloader  = reinterpret_cast<SetPathReloader>(GetProcAddress(GetModuleHandleW(L"EngineRuntime.dll"), "SetPluginPathReloader"));
		if (!setPathReloader)
			throw std::runtime_error("Plugin path reload entry point missing");
		setPathReloader(&ReloadHostedPluginFromFile);
		using SetUnloader = void(FT_CALL*)(Foxtrot::Status(FT_CALL*)(const char*) noexcept) noexcept;
		auto setUnloader  = reinterpret_cast<SetUnloader>(GetProcAddress(GetModuleHandleW(L"EngineRuntime.dll"), "SetPluginUnloader"));
		if (!setUnloader)
			throw std::runtime_error("Plugin unload entry point missing");
		setUnloader(&UnloadHostedPlugin);
		Foxtrot::RuntimeControl* control = static_cast<Foxtrot::RuntimeControl*>(runtime->Query(runtime->Instance, "RuntimeControl"));
		if (!control)
			throw std::runtime_error("Runtime control API missing");

		int sessionResult = 1;
		{
			// Stop while EngineRuntime.dll remains loaded; ~StopWorld must run before FinalizeServices/FreeLibrary.
			struct StopWorld
			{
				Foxtrot::RuntimeControl* Control;
				~StopWorld()
				{
					if (Control && Control->Stop)
						Control->Stop();
				}
			} stop{ control };

			if (failAfterRuntime)
				throw std::runtime_error("Injected startup failure after Runtime");

			auto attach = [&](const wchar_t* file, const char* name) {
				const Foxtrot::ModuleAPI* module = modules.Load(file, name);
				if (control->Attach(name, module->Query(module->Instance, "LegacyPlugin")) != Foxtrot::Status::Ok)
					throw std::runtime_error("Cannot attach plugin to runtime");
			};

			// DLL List stores the plugin id. D3D11's file and module name are FoxtrotD3D11.
			auto resolveModule = [](const Common::FTDS::String& entry, Common::FTDS::String& fileName, Common::FTDS::String& moduleName) {
				if (entry.Equal("D3D11") || entry.Equal("FoxtrotD3D11"))
				{
					fileName.Assign(Common::DLLPath::D3D11);
					moduleName.Assign("FoxtrotD3D11");
					return;
				}
				fileName.Assign(entry);
				fileName.Append(".dll");
				moduleName.Assign(entry);
			};

			Common::FTDS::Array<Common::FTDS::String>* dllList =
				static_cast<Common::FTDS::Array<Common::FTDS::String>*>(runtime->Query(runtime->Instance, "DLLList"));

			// Behaviors are registered in the project copy, not the DLL copied beside the editor.
			for (auto iter = dllList->Begin(); iter != dllList->End(); ++iter)
			{
				if ((*iter).IsEmpty())
					continue;

				Common::FTDS::String fileName;
				Common::FTDS::String moduleName;
				resolveModule(*iter, fileName, moduleName);
				const wchar_t* wideFile = fileName.WC_Str();
				attach(wideFile, moduleName.C_Str());
				delete[] wideFile;
			}
			if (editor)
				attach(L"Editor.dll", "Editor");

			sessionResult = control->Run(frames) == Foxtrot::Status::Ok ? 0 : 1;
		}

		// Release engine-owned allocations while DLLs stay mapped; dumping after FreeLibrary can AV in ucrtbased.
		modules.FinalizeServices();
		std::vector<HMODULE> modulesLeftLoaded;
		modules.DetachModulesForLeakDump(modulesLeftLoaded);
		ReportMemoryLeaksOnShutdown();
		for (HMODULE handle : modulesLeftLoaded)
		{
			if (handle)
				FreeLibrary(handle);
		}
		return sessionResult;
	}

	/// @brief Checks that the session's dynamically loaded engine modules have been released.
	/// @return True if the operation succeeds or the tested condition holds; otherwise false.
	bool ModulesUnloaded()
	{
		for (const auto* name : { L"Core.dll", L"EngineRuntime.dll", L"FoxtrotD3D11.dll", L"UI.dll", L"Physics2D.dll", L"Sound.dll", L"Game.dll", L"Editor.dll" })
		{
			if (GetModuleHandleW(name))
			{
				std::fprintf(stderr, "A module remained loaded after shutdown\n");
				return false;
			}
		}
		return true;
	}
} // namespace

/// @brief Parses launch options and runs the engine session, reporting failures through the process exit status.
/// @param argc Number of command-line arguments.
/// @param argv Null-terminated command-line argument strings.
/// @return Zero on success, or a nonzero failure status.
int main(int argc, char** argv)
{
	InitializeDebugMemoryLeakDetection();

	// Maximum number of engine update/render cycles that a session should execute.
	// When 0, no frame limit; run until the application requests exit, such as when the window closes.
	uint32_t frames			  = 0;
	unsigned sessions		  = 1;
	bool	 failAfterRuntime = false;
	bool	 editor			  = false;
#ifdef FOXTROT_EDITOR
	editor = true;
#endif
	for (int i = 1; i < argc; ++i)
	{
		if (std::strcmp(argv[i], "--smoke-test") == 0)
			frames = 3;
		if (std::strcmp(argv[i], "--reload-test") == 0)
		{
			frames	 = 3;
			sessions = 2;
		}
		if (std::strcmp(argv[i], "--fail-after-runtime") == 0)
			failAfterRuntime = true;
		if (std::strcmp(argv[i], "--editor") == 0)
		{
#ifndef FOXTROT_EDITOR
			std::fprintf(stderr, "Use the Foxtrot_Editor_Debug configuration for Editor.\n");
			return 1;
#else
			editor = true;
#endif
		}
	}
	try
	{
		for (unsigned session = 0; session < sessions; ++session)
		{
			int result = RunSession(frames, editor, failAfterRuntime);
			if (!ModulesUnloaded())
				return 2;
			if (result)
				return result;
		}
		return 0;
	}
	catch (const std::exception& e)
	{
		std::fprintf(stderr, "Foxtrot startup failed: %s\n", e.what());
		return ModulesUnloaded() ? 1 : 2;
	}
}

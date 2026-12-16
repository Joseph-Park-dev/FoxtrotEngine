#include <cstdio>
#include <cstring>
#include <filesystem>
#include <stdexcept>
#include <fstream>
#include <vector>
#include <Shlwapi.h>
#ifdef _DEBUG
	#include <crtdbg.h>
	#include <DbgHelp.h>
	#include <Windows.h>
	#pragma comment(lib, "dbghelp.lib")
#endif

#include "ModuleHost.h"
#include "Foxtrot/Runtime/RuntimeApi.h"
#include "FileSystem/DLLPath.h"
#include "FileSystem/GraphicsPluginId.h"
#include "FTDS/Static/Array.h"
#include "FTDS/Static/FTString.h"
#include "Debugging/DebugMemAlloc.h"

namespace
{
	void ReleaseFileIOHelperSessionIfLoaded() noexcept
	{
		HMODULE core = GetModuleHandleW(L"Core.dll");
		if (!core)
			return;
		using ReleaseFn = void(__cdecl*)() noexcept;
		auto release = reinterpret_cast<ReleaseFn>(GetProcAddress(core, "FtReleaseFileIOHelperSession"));
		if (release)
			release();
	}

	ModuleHost* gModules = nullptr;

#ifdef _DEBUG
	_CrtMemState gSessionMemCheckpoint{};
	bool		 gSessionMemCheckpointValid = false;
	long		 gCrtBreakAllocId			= 0;
	bool		 gCrtBreakAllocLogged		= false;

	static int __cdecl CrtBreakAllocHook(
		int						allocType,
		void*					userData,
		size_t					size,
		int						blockType,
		long					requestNumber,
		const unsigned char*	filename,
		int						lineNumber) noexcept
	{
		(void)userData;
		(void)blockType;
		if (allocType != _HOOK_ALLOC || gCrtBreakAllocId <= 0 || requestNumber != gCrtBreakAllocId || gCrtBreakAllocLogged)
			return TRUE;

		gCrtBreakAllocLogged = true;
		std::fprintf(stderr, "CRT break-alloc site {%ld}: %zu bytes", requestNumber, size);
		if (filename && filename[0] != '\0')
			std::fprintf(stderr, " at %s(%d)", filename, lineNumber);
		std::fprintf(stderr, "\n");

		void* trace[24]{};
		const USHORT frameCount = CaptureStackBackTrace(2, 24, trace, nullptr);

		static bool symReady = false;
		if (!symReady)
		{
			SymSetOptions(SYMOPT_DEFERRED_LOADS | SYMOPT_UNDNAME | SYMOPT_LOAD_LINES);
			SymInitialize(GetCurrentProcess(), nullptr, TRUE);
			symReady = true;
		}

		for (USHORT i = 0; i < frameCount; ++i)
		{
			const DWORD64 address = reinterpret_cast<DWORD64>(trace[i]);
			alignas(SYMBOL_INFO) unsigned char symbolStorage[sizeof(SYMBOL_INFO) + MAX_SYM_NAME]{};
			auto* symbol = reinterpret_cast<PSYMBOL_INFO>(symbolStorage);
			symbol->SizeOfStruct = sizeof(SYMBOL_INFO);
			symbol->MaxNameLen   = MAX_SYM_NAME;
			DWORD64 displacement = 0;
			if (SymFromAddr(GetCurrentProcess(), address, &displacement, symbol))
			{
				std::fprintf(stderr, "  stack[%u] %s+0x%llX\n", i, symbol->Name, displacement);
				continue;
			}

			IMAGEHLP_MODULE64 module{};
			module.SizeOfStruct = sizeof(module);
			if (SymGetModuleInfo64(GetCurrentProcess(), address, &module))
				std::fprintf(stderr, "  stack[%u] %s+0x%llX\n", i, module.ModuleName, address - module.BaseOfImage);
			else
				std::fprintf(stderr, "  stack[%u] %p\n", i, trace[i]);
		}

		std::fprintf(stderr, "Attach VS and re-run with the same --break-alloc for first-chance break if PCs are ambiguous.\n");
		return TRUE;
	}

	enum class LeakDumpMode
	{
		Off		= 0,
		Crt		= 1,
		Session = 2,
		Both	= 3,
	};

	LeakDumpMode gLeakDumpMode		   = LeakDumpMode::Crt;
	bool		 gLeakDumpArgExplicit = false;

	void DumpCrtLeaksSeh() noexcept
	{
		__try
		{
			_CrtDumpMemoryLeaks();
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			std::fprintf(stderr, "CRT _CrtDumpMemoryLeaks skipped (AV in ucrtbased — heap likely corrupt at shutdown).\n");
		}
	}

	void DumpSessionLeaksSeh() noexcept
	{
		if (!gSessionMemCheckpointValid)
		{
			std::fprintf(stderr, "CRT session leak dump skipped (no checkpoint).\n");
			return;
		}
		__try
		{
			_CrtMemDumpAllObjectsSince(&gSessionMemCheckpoint);
		}
		__except (EXCEPTION_EXECUTE_HANDLER)
		{
			gSessionMemCheckpointValid = false;
			std::fprintf(stderr, "CRT _CrtMemDumpAllObjectsSince skipped (AV in ucrtbased).\n");
		}
	}
#endif

	/// @brief Enables CRT allocation tracking and routes leak reports to the debugger Output window.
	/// @param breakAllocId CRT allocation order from leak dump `{nnn}`; use `--break-alloc=nnn` under the debugger.
	void InitializeDebugMemoryLeakDetection(long breakAllocId) noexcept
	{
#ifdef _DEBUG
		gCrtBreakAllocId = breakAllocId;

		int crtFlags = _CrtSetDbgFlag(_CRTDBG_REPORT_FLAG);
		crtFlags |= _CRTDBG_ALLOC_MEM_DF;
		_CrtSetDbgFlag(crtFlags);

		_CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_DEBUG);
		_CrtSetReportMode(_CRT_ERROR, _CRTDBG_MODE_DEBUG);
		_CrtSetReportMode(_CRT_ASSERT, _CRTDBG_MODE_DEBUG);

		if (0 < gCrtBreakAllocId)
		{
			_CrtSetAllocHook(CrtBreakAllocHook);
			if (IsDebuggerPresent())
			{
				_CrtSetBreakAlloc(gCrtBreakAllocId);
				std::fprintf(
					stderr,
					"CRT break-alloc: debugger attached — breaking on allocation {%ld} (first chance).\n",
					gCrtBreakAllocId);
			}
			else
			{
				std::fprintf(
					stderr,
					"CRT break-alloc: logging allocation {%ld} via alloc hook (no debugger). Attach VS to break on first chance.\n",
					gCrtBreakAllocId);
			}
		}
#endif
	}

#ifdef _DEBUG
	/// @brief Parses `--break-alloc=123` from argv before the CRT heap hook is enabled.
	long ParseBreakAllocArg(int argc, char** argv) noexcept
	{
		constexpr const char* prefix = "--break-alloc=";
		const size_t			prefixLen = std::strlen(prefix);
		for (int i = 1; i < argc; ++i)
		{
			if (!argv[i] || std::strncmp(argv[i], prefix, prefixLen) != 0)
				continue;
			const char* value = argv[i] + prefixLen;
			if (!value[0])
				continue;
			char*		end	  = nullptr;
			const long	id	  = std::strtol(value, &end, 10);
			if (end != value && 0 < id)
				return id;
		}
		return 0;
	}

	/// @brief Parses `--leak-dump=off|crt|session|both` (default crt).
	LeakDumpMode ParseLeakDumpArg(int argc, char** argv) noexcept
	{
		constexpr const char* prefix = "--leak-dump=";
		const size_t			prefixLen = std::strlen(prefix);
		for (int i = 1; i < argc; ++i)
		{
			if (!argv[i] || std::strncmp(argv[i], prefix, prefixLen) != 0)
				continue;
			gLeakDumpArgExplicit = true;
			const char* value	 = argv[i] + prefixLen;
			if (std::strcmp(value, "off") == 0)
				return LeakDumpMode::Off;
			if (std::strcmp(value, "session") == 0)
				return LeakDumpMode::Session;
			if (std::strcmp(value, "both") == 0)
				return LeakDumpMode::Both;
			return LeakDumpMode::Crt;
		}
		return LeakDumpMode::Crt;
	}
#endif

	/// @brief Writes unfreed DBG_NEW allocations to the Output window when the process shuts down.
	void ReportMemoryLeaksOnShutdown() noexcept
	{
#ifdef _DEBUG
		if (gLeakDumpMode == LeakDumpMode::Off)
		{
			std::fprintf(stderr, "CRT leak dump disabled (--leak-dump=off or break-alloc without --leak-dump=).\n");
			return;
		}

		if (!_CrtCheckMemory())
		{
			std::fprintf(
				stderr,
				"CRT heap failed _CrtCheckMemory at shutdown; leak dump skipped (fix double-free / overrun first).\n");
			return;
		}

		_CrtSetReportMode(_CRT_WARN, _CRTDBG_MODE_DEBUG | _CRTDBG_MODE_FILE);
		_CrtSetReportFile(_CRT_WARN, _CRTDBG_FILE_STDERR);

		switch (gLeakDumpMode)
		{
			case LeakDumpMode::Off:
				break;
			case LeakDumpMode::Crt:
				DumpCrtLeaksSeh();
				break;
			case LeakDumpMode::Session:
				DumpSessionLeaksSeh();
				break;
			case LeakDumpMode::Both:
				DumpCrtLeaksSeh();
				DumpSessionLeaksSeh();
				break;
		}

		std::fprintf(
			stderr,
			"CRT leak triage: --break-alloc=nnn under debugger; --leak-dump=off|crt|session|both.\n"
			"VS may break first-chance on ucrtbased during dump — press Continue (F5); SEH may swallow the AV.\n");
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
		static constexpr size_t kMaxLeakDumpModules = 24;
		HMODULE					moduleHandles[kMaxLeakDumpModules]{};
		size_t					moduleHandleCount = 0;
		int						sessionResult	  = 1;

		{
			ModuleHost modules;
			gModules = &modules;
			struct ClearHost
			{
				~ClearHost() { gModules = nullptr; }
			} clearHost;

			// Foundation + runtime both live in Core.dll (Phase B: no EngineRuntime.dll in the host).
			modules.Load(L"Core.dll", "Core");
		const Foxtrot::ModuleAPI* runtime = modules.Load(L"Core.dll", "EngineRuntime", "FtGetRuntimeModuleAPI");
		using SetReloader				  = void(FT_CALL*)(Foxtrot::Status(FT_CALL*)(const char*) noexcept) noexcept;
		auto setReloader				  = reinterpret_cast<SetReloader>(GetProcAddress(GetModuleHandleW(L"Core.dll"), "SetPluginReloader"));
		if (!setReloader)
			throw std::runtime_error("Plugin reload entry point missing");
		setReloader(&ReloadHostedPlugin);
		using SetPathReloader = void(FT_CALL*)(Foxtrot::Status(FT_CALL*)(const char*, const wchar_t*) noexcept) noexcept;
		auto setPathReloader  = reinterpret_cast<SetPathReloader>(GetProcAddress(GetModuleHandleW(L"Core.dll"), "SetPluginPathReloader"));
		if (!setPathReloader)
			throw std::runtime_error("Plugin path reload entry point missing");
		setPathReloader(&ReloadHostedPluginFromFile);
		using SetUnloader = void(FT_CALL*)(Foxtrot::Status(FT_CALL*)(const char*) noexcept) noexcept;
		auto setUnloader  = reinterpret_cast<SetUnloader>(GetProcAddress(GetModuleHandleW(L"Core.dll"), "SetPluginUnloader"));
		if (!setUnloader)
			throw std::runtime_error("Plugin unload entry point missing");
		setUnloader(&UnloadHostedPlugin);
		Foxtrot::RuntimeControl* control = static_cast<Foxtrot::RuntimeControl*>(runtime->Query(runtime->Instance, "RuntimeControl"));
		if (!control)
			throw std::runtime_error("Runtime control API missing");

			// Stop while Core.dll remains loaded; ~StopWorld must run before FinalizeServices/FreeLibrary.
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

			// DLL List stores the plugin id. Graphics plugin file is FoxtrotDX11.dll (legacy ids still accepted).
			auto resolveModule = [](const Common::FTDS::String& entry, Common::FTDS::String& fileName, Common::FTDS::String& moduleName) {
				if (Common::IsGraphicsPluginModuleName(entry))
				{
					fileName.Assign(Common::DLLPath::DX11);
					moduleName.Assign("FoxtrotDX11");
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

			// Release engine-owned allocations while DLLs stay mapped; dumping after FreeLibrary can AV in ucrtbased.
			modules.FinalizeServices();
			std::vector<HMODULE> modulesLeftLoaded;
			modules.DetachModulesForLeakDump(modulesLeftLoaded);
			for (HMODULE handle : modulesLeftLoaded)
			{
				if (!handle || kMaxLeakDumpModules <= moduleHandleCount)
					continue;
				moduleHandles[moduleHandleCount++] = handle;
			}
		}

		ReleaseFileIOHelperSessionIfLoaded();
		ReportMemoryLeaksOnShutdown();
		for (size_t i = 0; i < moduleHandleCount; ++i)
			FreeLibrary(moduleHandles[i]);
		return sessionResult;
	}

	/// @brief Checks that the session's dynamically loaded engine modules have been released.
	/// @return True if the operation succeeds or the tested condition holds; otherwise false.
	bool ModulesUnloaded()
	{
		for (const auto* name : { L"Core.dll", L"GenericData.dll", L"FoxtrotDX11.dll", L"WinInputSystem.dll", L"UI.dll", L"Physics2D.dll", L"Sound.dll", L"Game.dll", L"Editor.dll" })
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
#ifdef _DEBUG
	const long breakAllocId = ParseBreakAllocArg(argc, argv);
	gLeakDumpMode			= ParseLeakDumpArg(argc, argv);
	// Exit-time CRT dump often AVs under a corrupted shutdown heap; break-alloc runs at allocation time instead.
	if (0 < breakAllocId && !gLeakDumpArgExplicit)
		gLeakDumpMode = LeakDumpMode::Off;
	// Multi-DLL editor shutdown frequently trips first-chance AV inside ucrtbased during full heap walks.
#ifdef FOXTROT_EDITOR
	if (!gLeakDumpArgExplicit)
		gLeakDumpMode = LeakDumpMode::Off;
#endif
#else
	const long breakAllocId = 0;
#endif
	InitializeDebugMemoryLeakDetection(breakAllocId);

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

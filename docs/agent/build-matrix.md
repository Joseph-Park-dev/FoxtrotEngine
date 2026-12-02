# MSBuild matrix (agent on-demand)

Solution: `FoxtrotEngine_DirectX.sln` (repo root). Prefer **x64** configurations. Use Developer PowerShell or VS MSBuild.

## Infer projects from paths

| Path prefix | Primary `.vcxproj` | Usually also build |
|-------------|-------------------|---------------------|
| `Engine/Core/` | `Engine/Core/Core.vcxproj` | EngineRuntime, D3D11 if interfaces changed |
| `Engine/EngineRuntime/` | `Engine/EngineRuntime/EngineRuntime.vcxproj` | D3D11, Main for smoke |
| `Engine/D3D11/` | `Engine/D3D11/D3D11.vcxproj` | Main |
| `Engine/Game/` | `Engine/Game/Game.vcxproj` | Main |
| `Engine/Editor/` | `Engine/Editor/Editor.vcxproj` | D3D11, EngineRuntime; config `Foxtrot_Editor_Debug` for editor EXE |
| `Engine/Main/` | `Engine/Main/Main.vcxproj` | Upstream DLLs as needed |
| `Engine/Physics2D/` | `Engine/Physics2D/Physics2D.vcxproj` | EngineRuntime if ABI touch |
| `Engine/Sound/` | `Engine/Sound/Sound.vcxproj` | — |
| `Engine/UI/` | `Engine/UI/UI.vcxproj` | — |
| `Engine/Graphics/` | (headers / utility) | D3D11, Editor after `I*` changes |
| `Engine/InputSystem/` | (headers / utility) | EngineRuntime after `IInputDevice` changes |
| `Engine/Math/` | `Engine/Math/Math.vcxproj` | Rebuild failing linker consumer |
| `Engine/GenericData/` | `Engine/GenericData/GenericData.vcxproj` | Rebuild failing linker consumer |

Adjust if `git diff` shows multiple areas — build **union of minimal targets**, not the whole solution.

## Example commands

From repo root (paths may vary with VS install):

```powershell
$msbuild = & "${env:ProgramFiles}\Microsoft Visual Studio\2022\Community\MSBuild\Current\Bin\MSBuild.exe"
& $msbuild "D:\2026_01\FoxtrotEngine\Engine\Game\Game.vcxproj" /p:Configuration=Debug /p:Platform=x64 /m
```

Project-only build is preferred over:

```powershell
& $msbuild "D:\2026_01\FoxtrotEngine\FoxtrotEngine_DirectX.sln" /m
```

Use full solution when ModuleHost, shared props, or multiple unrelated DLLs changed in one slice.

## Configuration notes

- **Game.exe:** Main + runtime DLL load order — see `Engine/Main/src/ModuleHost.cpp`
- **FoxtrotEditor.exe:** Editor-related solution configuration (not plain Debug in some setups); confirm in Configuration Manager if build fails

## Agent behavior

1. `git diff --name-only` → map to table
2. Build smallest set; on error, fix and **rebuild same project**
3. Report: projects built, configuration, error count
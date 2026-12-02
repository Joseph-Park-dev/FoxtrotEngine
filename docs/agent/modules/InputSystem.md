# Module: InputSystem (header utility)

**Path:** `Engine/InputSystem/` · **Project:** `InputSystem.vcxproj` (`ConfigurationType=Utility`)  
**Output:** No DLL — **`IInputDevice` contract**; polling implementation in **EngineRuntime**

## Role

Input abstraction header: `include/InputSystem/IInputDevice.h` (also `include/IInputDevice.h`).

## Implementation location

- **Concrete device:** `Engine/EngineRuntime/include/InputSystem/D3D11InputDevice.h` + `src/InputSystem/D3D11InputDevice.cpp`
- **Factory hook:** Runtime `include/Factory/IInputSysFactory.h`
- Message pump and per-frame poll live in Runtime loop (ARCHITECTURE input §)

## Agent rules

- Extend **interface** here only if adding cross-backend input API
- Win32 polling / focus rules: change **Runtime**, not Game.dll
- Mouse coords: signed client space; scene hover uses displayed image — see ARCHITECTURE

## Typical feature touches

| Change | Start here |
|--------|------------|
| New input device API | `IInputDevice.h` |
| Polling / focus / wheel | `D3D11InputDevice.cpp`, Runtime platform window |
| Bind to gameplay | components in Runtime/Game via existing input path |

## Build verify

After header change: `EngineRuntime.vcxproj`. InputSystem utility alone does not emit binaries.

## Deep detail

`docs/agent/modules/EngineRuntime.md` — platform and input compat.
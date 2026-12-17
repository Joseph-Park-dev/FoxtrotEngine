@echo off
setlocal EnableExtensions

rem Unloads Game.dll in a running FoxtrotEditor, builds a Visual Studio project, then loads Game.dll again.
rem Usage: build-game.bat [Configuration] [Platform] [Project] [PluginDir] [--hold-console]
rem Project is a .vcxproj path, or a project name inside FoxtrotEngine_DirectX.sln.
rem Defaults: Foxtrot_Editor_Debug x64 Game
rem PluginDir receives Game.dll after a successful link. FoxtrotEditor defaults to Builds\x64\Foxtrot_Editor_Debug under the open project.
rem The project file's GamePluginDir is used when PluginDir is omitted.

set "CONFIG=%~1"
set "PLATFORM=%~2"
set "PROJECT=%~3"
set "PLUGINDIR=%~4"
set "HOLD_CONSOLE=%~5"
if "%CONFIG%"=="" set "CONFIG=Foxtrot_Editor_Debug"
if "%PLATFORM%"=="" set "PLATFORM=x64"
if "%PROJECT%"=="" set "PROJECT=Game"
if not "%PLUGINDIR%"=="" if "%PLUGINDIR:~-1%"=="\" set "PLUGINDIR=%PLUGINDIR:~0,-1%"
set "SCRIPT_EXIT=0"

rem FoxtrotEditor may spawn cmd with a minimal PATH; use fully qualified system tools.
if not defined SystemRoot set "SystemRoot=C:\Windows"
set "SYS32=%SystemRoot%\System32"
set "PATH=%SYS32%;%SystemRoot%;%PATH%"
set "TASKLIST=%SYS32%\tasklist.exe"
set "FIND_EXE=%SYS32%\find.exe"
set "FINDSTR=%SYS32%\findstr.exe"
set "PING=%SYS32%\ping.exe"

pushd "%~dp0.."
set "ROOT=%CD%"
popd

set "REQ_DIR=%TEMP%\FoxtrotEngine"
set "REQ=%REQ_DIR%\game-dll.req"
set "ACK=%REQ_DIR%\game-dll.ack"
set "BUILDLOG=%REQ_DIR%\game-build.log"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
    echo vswhere.exe was not found. Install Visual Studio with the C++ workload.
    set "SCRIPT_EXIT=1"
    goto :Leave
)

set "VSINSTALL="
for /f "usebackq delims=" %%I in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild -property installationPath`) do set "VSINSTALL=%%I"
if not defined VSINSTALL (
    echo Visual Studio with MSBuild was not found.
    set "SCRIPT_EXIT=1"
    goto :Leave
)

set "MSBUILD=%VSINSTALL%\MSBuild\Current\Bin\MSBuild.exe"
if not exist "%MSBUILD%" (
    echo MSBuild.exe was not found.
    set "SCRIPT_EXIT=1"
    goto :Leave
)

if not exist "%REQ_DIR%" mkdir "%REQ_DIR%"

"%TASKLIST%" /FI "IMAGENAME eq FoxtrotEditor.exe" | "%FIND_EXE%" /I "FoxtrotEditor.exe" >nul
if errorlevel 1 (
    echo FoxtrotEditor.exe is not running. Building Game.dll.
    goto :BuildGame
)

echo Unloading Game.dll...
call :RequestGameDll unload
if errorlevel 1 (
    set "SCRIPT_EXIT=1"
    goto :Leave
)

:BuildGame
if exist "%BUILDLOG%" del /q "%BUILDLOG%" >nul 2>&1
echo Game project build started.>>"%BUILDLOG%"
rem A .vcxproj path is built directly. A project name is a target in the engine solution.
rem Names such as "-GooCat Studio- Kill Module" are files, not solution targets.
rem Link beside the editor, then copy Game.dll into PluginDir.
rem A unique PDB avoids LNK1201 while the debugger still has the previous PDB open.
rem Linking straight into Plugins deletes Game.dll when that write fails.
set "PROJECTFILE="
if /I "%PROJECT:~-8%"==".vcxproj" (
    set "PROJECTFILE=%PROJECT%"
) else if not "%PLUGINDIR%"=="" if exist "%PLUGINDIR%\..\%PROJECT%.vcxproj" (
    set "PROJECTFILE=%PLUGINDIR%\..\%PROJECT%.vcxproj"
)
set "BUILD_ERROR=0"
if defined PROJECTFILE (
    if not "%PLUGINDIR%"=="" (
        echo Building "%PROJECTFILE%" ^(%CONFIG%^|%PLATFORM%^) into "%PLUGINDIR%"...
        "%MSBUILD%" "%PROJECTFILE%" /m /nologo /v:minimal /p:Configuration=%CONFIG% /p:Platform=%PLATFORM% /p:BuildProjectReferences=false /p:HotReloadId=%RANDOM%%RANDOM% "/p:GamePluginDir=%PLUGINDIR%\\" >>"%BUILDLOG%" 2>&1
    ) else (
        echo Building "%PROJECTFILE%" ^(%CONFIG%^|%PLATFORM%^)...
        "%MSBUILD%" "%PROJECTFILE%" /m /nologo /v:minimal /p:Configuration=%CONFIG% /p:Platform=%PLATFORM% /p:BuildProjectReferences=false /p:HotReloadId=%RANDOM%%RANDOM% >>"%BUILDLOG%" 2>&1
    )
) else if not "%PLUGINDIR%"=="" (
    echo Building %PROJECT% ^(%CONFIG%^|%PLATFORM%^) into "%PLUGINDIR%"...
    "%MSBUILD%" "%ROOT%\FoxtrotEngine_DirectX.sln" /t:"%PROJECT%" /m /nologo /v:minimal /p:Configuration=%CONFIG% /p:Platform=%PLATFORM% /p:BuildProjectReferences=false /p:HotReloadId=%RANDOM%%RANDOM% "/p:GamePluginDir=%PLUGINDIR%\\" >>"%BUILDLOG%" 2>&1
) else (
    echo Building %PROJECT% ^(%CONFIG%^|%PLATFORM%^)...
    "%MSBUILD%" "%ROOT%\FoxtrotEngine_DirectX.sln" /t:"%PROJECT%" /m /nologo /v:minimal /p:Configuration=%CONFIG% /p:Platform=%PLATFORM% /p:BuildProjectReferences=false /p:HotReloadId=%RANDOM%%RANDOM% >>"%BUILDLOG%" 2>&1
)
if errorlevel 1 (
    set "BUILD_ERROR=1"
    echo.
    echo MSBuild reported errors for "%PROJECT%".
)

"%TASKLIST%" /FI "IMAGENAME eq FoxtrotEditor.exe" | "%FIND_EXE%" /I "FoxtrotEditor.exe" >nul
if errorlevel 1 (
    if not "%BUILD_ERROR%"=="0" (
        set "SCRIPT_EXIT=1"
        goto :Leave
    )
    echo Built %PROJECT%. FoxtrotEditor.exe is not running, so Game.dll was not reloaded.
    goto :Leave
)

echo Reloading Game.dll...
call :RequestGameDll reload
set "RELOAD_ERROR=%ERRORLEVEL%"
if not "%BUILD_ERROR%"=="0" (
    set "SCRIPT_EXIT=1"
    echo Skipping Game.dll reload because the build failed.
    goto :Leave
)
set "SCRIPT_EXIT=%RELOAD_ERROR%"
goto :Leave

:RequestGameDll
del /q "%ACK%" 2>nul
del /q "%REQ%" 2>nul
>"%REQ%.tmp" echo %~1
move /y "%REQ%.tmp" "%REQ%" >nul
if errorlevel 1 (
    echo Could not write %REQ%.
    exit /b 1
)
set /a TRIES=0

:WaitAck
if exist "%ACK%" goto :ReadAck
set /a TRIES+=1
if %TRIES% GEQ 20 (
    echo FoxtrotEditor did not respond to %~1.
    echo Rebuild and restart the editor so it watches %%TEMP%%\FoxtrotEngine\game-dll.req.
    exit /b 1
)
"%PING%" -n 2 127.0.0.1 >nul
goto :WaitAck

:ReadAck
"%FINDSTR%" /b /i /c:"ok" "%ACK%" >nul
if errorlevel 1 (
    echo FoxtrotEditor failed to %~1 Game.dll.
    exit /b 1
)
exit /b 0

:Leave
if /I "%HOLD_CONSOLE%"=="--hold-console" pause
exit /b %SCRIPT_EXIT%

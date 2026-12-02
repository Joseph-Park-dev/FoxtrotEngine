@echo off
setlocal EnableExtensions

rem Editor refresh wrapper: runs build-game.bat, then always waits for a key.
rem Usage: same arguments as build-game.bat (Configuration, Platform, Project, PluginDir).

title Foxtrot game refresh build
call "%~dp0build-game.bat" %*
set "ERR=%ERRORLEVEL%"
echo.
if not "%ERR%"=="0" (
    echo Build or reload failed ^(error %ERR%^). Review the MSBuild messages above.
) else (
    echo Build finished.
)
echo.
echo Press any key to close this window...
pause >nul
exit /b %ERR%
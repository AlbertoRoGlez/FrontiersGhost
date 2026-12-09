@echo off
rem Builds the mod and installs it to dist\ and <game>\Mods\FrontiersGhost.
setlocal
set VS=C:\Program Files\Microsoft Visual Studio\2022\Community
set PATH=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer;%PATH%
call "%VS%\VC\Auxiliary\Build\vcvars64.bat" >nul || exit /b 1
set PATH=%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin;%VS%\Common7\IDE\CommonExtensions\Microsoft\CMake\Ninja;%PATH%
cd /d "%~dp0"
cmake --preset x64-release %* || exit /b 1
cmake --build --preset x64-release || exit /b 1
cmake --install out\build\x64-release || exit /b 1

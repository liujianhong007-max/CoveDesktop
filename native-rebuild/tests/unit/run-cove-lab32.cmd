@echo off
setlocal
pushd "%~dp0..\.." || exit /b 1
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvarsall.bat" x64 >nul || exit /b 1
set dst=..\build-artifacts\native-rebuild\release
cl /nologo /std:c++17 /EHsc /utf-8 /MT /O2 /DUNICODE /D_UNICODE /DNOMINMAX /DWIN32_LEAN_AND_MEAN /I. tests\unit\cove_lab32.cpp platform\windows\minimize_animation\dock_genie_renderer.cpp /Fo%dst%\ /Fe%dst%\lab32.exe %dst%\platform\windows\minimize_animation\lume-minimize-animation-core.lib user32.lib gdi32.lib d3d11.lib dxgi.lib dcomp.lib d3dcompiler.lib dwmapi.lib windowscodecs.lib ole32.lib uuid.lib psapi.lib
if errorlevel 1 exit /b 1
pushd "%dst%" || exit /b 1
lab32.exe
set result=%errorlevel%
popd
popd
exit /b %result%

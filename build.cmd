@echo off
setlocal
pushd "%~dp0"
call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat"
if errorlevel 1 goto fail
set "WEAVER_CMAKE=C:\Program Files\JetBrains\CLion 2026.2.3.1\bin\cmake\win\x64\bin\cmake.exe"
set "WEAVER_NINJA=C:\Program Files\JetBrains\CLion 2026.2.3.1\bin\ninja\win\x64\ninja.exe"
"%WEAVER_CMAKE%" -S . -B build\press-ninja -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_MAKE_PROGRAM=%WEAVER_NINJA%" -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl
if errorlevel 1 goto fail
"%WEAVER_CMAKE%" --build build\press-ninja --parallel 6
if errorlevel 1 goto fail
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\binding\build.ps1
if errorlevel 1 goto fail
"%WEAVER_CMAKE%" --build build\press-ninja --target test
if errorlevel 1 goto fail
popd
exit /b 0
:fail
popd
exit /b 1

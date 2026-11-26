@echo off
setlocal
pushd "%~dp0"

call "C:\Program Files (x86)\Microsoft Visual Studio\2022\BuildTools\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 goto fail

rem Keep cl /showIncludes in English so Ninja sees stable dependency lines.
set "VSLANG=1033"

set "WEAVER_CMAKE=C:\Program Files\JetBrains\CLion 2026.3.0.1\bin\cmake\win\x64\bin\cmake.exe"
if not exist "%WEAVER_CMAKE%" set "WEAVER_CMAKE=cmake"
set "WEAVER_NINJA=C:\Program Files\JetBrains\CLion 2026.3.0.1\bin\ninja\win\x64\ninja.exe"
if not exist "%WEAVER_NINJA%" set "WEAVER_NINJA=ninja"

"%WEAVER_CMAKE%" -S . -B build\release -G Ninja -DCMAKE_BUILD_TYPE=Release "-DCMAKE_MAKE_PROGRAM=%WEAVER_NINJA%" -DCMAKE_C_COMPILER=cl -DCMAKE_CXX_COMPILER=cl "-DWEAVER_RUNTIME_DIRECTORY=%CD%\bin\FreeCum"
if errorlevel 1 goto fail

"%WEAVER_CMAKE%" --build build\release --parallel 6
if errorlevel 1 goto fail

powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\autodumper\build.ps1
if errorlevel 1 goto fail

powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\launcher\build.ps1
if errorlevel 1 goto fail

echo.
echo Готово: bin\FreeCum\Release\weaver.dll и WeaverLoader.exe.
popd
exit /b 0

:fail
echo.
echo Сборка не удалась.
popd
exit /b 1

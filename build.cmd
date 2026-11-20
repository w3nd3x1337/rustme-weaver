@echo off
setlocal
pushd "%~dp0"
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if exist "%VSWHERE%" for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe`) do set "CLIENT_MSBUILD=%%i"
if not defined CLIENT_MSBUILD set "CLIENT_MSBUILD=%ProgramFiles(x86)%\Microsoft Visual Studio\2022\BuildTools\MSBuild\Current\Bin\MSBuild.exe"
if not exist "%CLIENT_MSBUILD%" goto fail
"%CLIENT_MSBUILD%" weaver.sln /m /p:Configuration=Release /p:Platform=x64 /nologo /verbosity:minimal
if errorlevel 1 goto fail
powershell.exe -NoProfile -ExecutionPolicy Bypass -File tools\binding\build.ps1
if errorlevel 1 goto fail
bin\HudAim\Release\RenderTest.exe
if errorlevel 1 goto fail
bin\HudAim\Release\GuiPreview.exe --verify
if errorlevel 1 goto fail
popd
exit /b 0
:fail
popd
exit /b 1

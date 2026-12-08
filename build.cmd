@echo off
setlocal

rem Build SnipeTiming.sln (Release x64). The DLL lands in
rem x64\Release\Plugins\SnipeTiming\SnipeTiming.dll.

set "ROOT=%~dp0"
set "SLN=%ROOT%SnipeTiming.sln"
set "MSBUILD="
set "VSROOT="
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"

if exist "%VSWHERE%" (
  for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.Component.MSBuild -find MSBuild\**\Bin\MSBuild.exe 2^>nul`) do if not defined MSBUILD set "MSBUILD=%%i"
  for /f "usebackq delims=" %%i in (`"%VSWHERE%" -latest -products * -property installationPath 2^>nul`) do if not defined VSROOT set "VSROOT=%%i"
)
if not defined MSBUILD (
  for /f "delims=" %%i in ('where msbuild 2^>nul') do if not defined MSBUILD set "MSBUILD=%%i"
)
if not defined MSBUILD (
  echo MSBuild was not found. Install Visual Studio with the "Desktop development with C++" workload.
  exit /b 1
)

rem Pick the toolset the installed Visual Studio actually has: VS 2026 uses v145,
rem VS 2022 uses v143. Set TOOLSET to force one.
if not defined TOOLSET (
  if defined VSROOT if exist "%VSROOT%\VC\Auxiliary\Build\Microsoft.VCToolsVersion.v145.default.txt" set "TOOLSET=v145"
)
if not defined TOOLSET set "TOOLSET=v143"

echo Using MSBuild: "%MSBUILD%"
echo Toolset:       %TOOLSET%
echo.

"%MSBUILD%" "%SLN%" /nologo /m /v:minimal /p:Configuration=Release /p:Platform=x64 /p:PlatformToolset=%TOOLSET% %*
if errorlevel 1 exit /b 1

set "DLL=%ROOT%x64\Release\Plugins\SnipeTiming\SnipeTiming.dll"
if not exist "%DLL%" (
  echo Build reported success but %DLL% is missing.
  exit /b 1
)
echo.
echo Built: "%DLL%"
exit /b 0

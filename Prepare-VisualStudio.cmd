@echo off
setlocal
if not "%~1"=="" set "QTDIR=%~1"
if not defined QTDIR set "QTDIR=%~dp0..\2\.tools\Qt\6.8.3\msvc2022_64"
if not exist "%QTDIR%\lib\cmake\Qt6\Qt6Config.cmake" (
  echo Set QTDIR to Qt MSVC x64 or pass its directory as the first argument.
  exit /b 1
)
set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" exit /b 1
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSROOT=%%I"
for /f "usebackq tokens=*" %%I in (`"%VSWHERE%" -latest -prerelease -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationVersion`) do set "VSBUILD=%%I"
if not defined VSROOT (
  echo Install Visual Studio with Desktop development with C++.
  exit /b 1
)
call "%VSROOT%\Common7\Tools\VsDevCmd.bat" -no_logo -arch=x64 -host_arch=x64
if errorlevel 1 exit /b 1
set "GENERATOR=Visual Studio 17 2022"
if "%VSBUILD:~0,2%"=="18" set "GENERATOR=Visual Studio 18 2026"
set "CMAKE=%VSROOT%\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
"%CMAKE%" -S "%~dp0." -B "%~dp0out\vs" -G "%GENERATOR%" -A x64 "-DCMAKE_GENERATOR_INSTANCE=%VSROOT%,version=%VSBUILD%" "-DCMAKE_PREFIX_PATH=%QTDIR%"
if errorlevel 1 exit /b 1
"%CMAKE%" --build "%~dp0out\vs" --config Release --target JasonStathamQuotes
if errorlevel 1 exit /b 1
echo Open the solution in "%~dp0out\vs". Select Release x64 and JasonStathamQuotes.
echo EXE: "%~dp0out\vs\Release\JasonStathamQuotes.exe"
endlocal

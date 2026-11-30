@echo off
setlocal
REM Build the Backrooms project with MSVC (Visual Studio 2022/2026, x64).
set "ROOT=%~dp0"
pushd "%ROOT%"

set "VSWHERE=%ProgramFiles(x86)%\Microsoft Visual Studio\Installer\vswhere.exe"
if not exist "%VSWHERE%" (
  echo [build] vswhere.exe not found. Install Visual Studio with the C++ workload.
  exit /b 1
)
for /f "usebackq tokens=*" %%i in (`"%VSWHERE%" -latest -products * -requires Microsoft.VisualStudio.Component.VC.Tools.x86.x64 -property installationPath`) do set "VSPATH=%%i"
if not defined VSPATH (
  echo [build] No Visual Studio C++ toolchain found.
  exit /b 1
)
call "%VSPATH%\VC\Auxiliary\Build\vcvars64.bat" >nul
if errorlevel 1 exit /b 1

if not exist build mkdir build

cl /nologo /std:c++17 /O2 /W3 /EHsc /MD /DSHADER_DIR="shaders/" ^
   /I third_party\glad\include ^
   /I third_party\glfw\glfw-3.4.bin.WIN64\include ^
   /I third_party\glm ^
   src\main.cpp src\Scene.cpp third_party\glad\src\glad.c ^
   /Fe:build\backrooms.exe ^
   /link third_party\glfw\glfw-3.4.bin.WIN64\lib-vc2022\glfw3.lib ^
   opengl32.lib user32.lib gdi32.lib shell32.lib

if errorlevel 1 (
  echo [build] FAILED
  popd
  exit /b 1
)

copy /Y third_party\glfw\glfw-3.4.bin.WIN64\lib-vc2022\glfw3.dll build\ >nul
echo [build] OK - build\backrooms.exe
popd
endlocal
@echo off
setlocal
cd /d "%~dp0"
if not exist build\backrooms.exe (
  echo [run] build\backrooms.exe not found, run build.bat first.
  exit /b 1
)
build\backrooms.exe %*
endlocal
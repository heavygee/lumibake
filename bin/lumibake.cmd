@echo off
setlocal
set "ROOT=%~dp0.."
set "BIN=%ROOT%\build\Release\lumibake.exe"
if not exist "%BIN%" set "BIN=%ROOT%\build\lumibake.exe"
if not exist "%BIN%" (
  echo lumibake is not built yet. Run: powershell -File scripts\build-windows.ps1 1>&2
  exit /b 1
)
if defined PROJECTM4_ROOT set "PATH=%PROJECTM4_ROOT%\bin;%PATH%"
if exist "C:\Users\heavygee\Documents\lumibake-42-src\projectm-install\bin" set "PATH=C:\Users\heavygee\Documents\lumibake-42-src\projectm-install\bin;%PATH%"
if exist "C:\Users\heavygee\Documents\lumibake-win\ffmpeg-7.1.1\ffmpeg-7.1.1-essentials_build\bin\ffmpeg.exe" (
  set "PATH=C:\Users\heavygee\Documents\lumibake-win\ffmpeg-7.1.1\ffmpeg-7.1.1-essentials_build\bin;%PATH%"
  if not defined LUMIBAKE_FFMPEG set "LUMIBAKE_FFMPEG=C:\Users\heavygee\Documents\lumibake-win\ffmpeg-7.1.1\ffmpeg-7.1.1-essentials_build\bin\ffmpeg.exe"
)
"%BIN%" %*

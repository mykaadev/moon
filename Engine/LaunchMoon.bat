@echo off
rem Opens the Launcher, where you make, build and open games
rem
rem   Engine\LaunchMoon.bat
rem
rem The first time, nothing is built yet, so it runs BuildEngine.bat first
setlocal
set "Launcher=%~dp0Binaries\Development\Launcher.exe"
if not exist "%Launcher%" call "%~dp0BuildEngine.bat" || exit /b 1
start "" /D "%~dp0." "%Launcher%"

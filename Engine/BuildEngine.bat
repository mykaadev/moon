@echo off
rem Builds the engine, the editor and the Launcher; the first build also gets the tools and libraries, about 750 MB
rem
rem   Engine\BuildEngine.bat [Debug|Development|Shipping]
rem
rem It runs Build.bat, which takes more options: see Docs\Technical\BuildSystem.md
call "%~dp0Build.bat" %*
if errorlevel 1 goto Failed
exit /b 0

rem The window stays open, so the error can be read after a double click
:Failed
set "Result=%errorlevel%"
echo The build stopped. Read the last lines above, then run it again.
pause
exit /b %Result%

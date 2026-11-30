@echo off
rem Builds the engine, or a game project that uses it, on Windows
rem Needs MSYS2's MinGW-w64 GCC 16.2 or newer, CMake and Ninja on PATH
rem
rem   Engine\Build.bat [Debug|Development|Shipping] [--project <folder or .project file>] [--test]
rem
rem Not yet tested on Windows

setlocal EnableDelayedExpansion

set "EngineDirectory=%~dp0"
set "EngineDirectory=%EngineDirectory:~0,-1%"
set "Configuration=Development"
set "Project="
set "RunTests=0"

:ParseArguments
if "%~1"=="" goto ArgumentsDone
if /I "%~1"=="Debug" set "Configuration=Debug"
if /I "%~1"=="Development" set "Configuration=Development"
if /I "%~1"=="Shipping" set "Configuration=Shipping"
if /I "%~1"=="--test" set "RunTests=1"
if /I "%~1"=="--project" (
    set "Project=%~2"
    shift
)
shift
goto ParseArguments
:ArgumentsDone

set "ExtraArguments="
if defined Project (
    for %%P in ("%Project%") do (
        if /I "%%~xP"==".project" (set "SourceDirectory=%%~dpP") else (set "SourceDirectory=%%~fP\")
    )
    set "SourceDirectory=!SourceDirectory:~0,-1!"
    set "ExtraArguments=-DENGINE_DIR=%EngineDirectory%"
) else (
    set "SourceDirectory=%EngineDirectory%"
)

set "BuildDirectory=%SourceDirectory%\Intermediate\%Configuration%"

if not exist "%BuildDirectory%\build.ninja" (
    cmake -S "%SourceDirectory%" -B "%BuildDirectory%" -G Ninja -DCMAKE_BUILD_TYPE=%Configuration% -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_EXPORT_COMPILE_COMMANDS=ON %ExtraArguments% || exit /b 1
)

cmake --build "%BuildDirectory%" || exit /b 1

if "%RunTests%"=="1" (
    ctest --test-dir "%BuildDirectory%" --output-on-failure || exit /b 1
)

@echo off
rem Builds the engine, or a game project that uses it, on Windows
rem Needs MSYS2's MinGW-w64 GCC 16.2 or newer, CMake and Ninja on PATH
rem
rem   Engine\Build.bat [Debug|Development|Shipping] [--project <folder or .project file>] [--target <name>] [--test] [--run] [--clean]
rem
rem Without --project, builds the engine: its libraries, the Launcher and the engine tests.
rem With --project, builds that game project. --target builds one program only, --test runs
rem the tests, --run starts the game or the Launcher (and alone builds only it), --clean
rem deletes the configuration's build files and programs first.
rem
setlocal EnableDelayedExpansion

set "EngineDirectory=%~dp0"
set "EngineDirectory=%EngineDirectory:~0,-1%"
set "Configuration=Development"
set "Project="
set "Target="
set "RunTests=0"
set "RunProgram=0"
set "Clean=0"

:ParseArguments
if "%~1"=="" goto ArgumentsDone
set "Known=0"
for %%C in (Debug Development Shipping) do if /I "%~1"=="%%C" (
    set "Configuration=%%C"
    set "Known=1"
)
if /I "%~1"=="--test" (
    set "RunTests=1"
    set "Known=1"
)
if /I "%~1"=="--run" (
    set "RunProgram=1"
    set "Known=1"
)
if /I "%~1"=="--clean" (
    set "Clean=1"
    set "Known=1"
)
if /I "%~1"=="--project" (
    if "%~2"=="" (
        echo --project requires a path. 1>&2
        exit /b 1
    )
    set "Project=%~2"
    set "Known=1"
    shift
)
if /I "%~1"=="--target" (
    if "%~2"=="" (
        echo --target requires a name. 1>&2
        exit /b 1
    )
    set "Target=%~2"
    set "Known=1"
    shift
)
if "!Known!"=="0" (
    echo Unknown argument '%~1'. 1>&2
    exit /b 1
)
shift
goto ParseArguments
:ArgumentsDone

if defined Project (
    if not exist "%Project%" (
        echo Project '%Project%' does not exist. 1>&2
        exit /b 1
    )
    set "ProjectName="
    set "ProjectCount=0"
    for %%P in ("%Project%") do (
        if /I "%%~xP"==".project" (
            if not exist "%%~fP" exit /b 1
            set "SourceDirectory=%%~dpP"
            set "ProjectName=%%~nP"
        ) else (
            if not exist "%%~fP\" (
                echo '%Project%' is not a project folder. 1>&2
                exit /b 1
            )
            set "SourceDirectory=%%~fP\"
            for %%F in ("%%~fP\*.project") do if exist "%%~fF" (
                set /a ProjectCount+=1
                set "ProjectName=%%~nF"
            )
            if not "!ProjectCount!"=="1" (
                echo Expected exactly one .project file in '%Project%', found !ProjectCount!. 1>&2
                exit /b 1
            )
        )
    )
    set "SourceDirectory=!SourceDirectory:~0,-1!"
    set "Program=!SourceDirectory!\Binaries\%Configuration%\!ProjectName!.exe"
    set "ProgramTarget=!ProjectName!Game"
) else (
    set "SourceDirectory=%EngineDirectory%"
    set "Program=%EngineDirectory%\Binaries\%Configuration%\Launcher.exe"
    set "ProgramTarget=Launcher"
)

set "BuildDirectory=%SourceDirectory%\Intermediate\%Configuration%"

rem Starting a program without tests builds only that program
if "%RunProgram%"=="1" if "%RunTests%"=="0" if not defined Target (
    set "Target=%ProgramTarget%"
)

if "%Clean%"=="1" (
    if exist "%BuildDirectory%" rmdir /s /q "%BuildDirectory%"
    if exist "%SourceDirectory%\Binaries\%Configuration%" rmdir /s /q "%SourceDirectory%\Binaries\%Configuration%"
)

rem Build files made in another folder, before the project or the engine moved, start over
set "Cache=%BuildDirectory%\CMakeCache.txt"
if exist "%Cache%" (
    set "BuiltFrom="
    set "BuiltWith="
    for /f "tokens=1,* delims==" %%A in ('findstr /b "CMAKE_HOME_DIRECTORY:INTERNAL=" "%Cache%"') do set "BuiltFrom=%%B"
    for /f "tokens=1,* delims==" %%A in ('findstr /b "ENGINE_DIR:" "%Cache%"') do set "BuiltWith=%%B"
    set "BuiltFrom=!BuiltFrom:/=\!"
    set "BuiltWith=!BuiltWith:/=\!"
    set "Moved=0"
    if /I not "!BuiltFrom!"=="%SourceDirectory%" set "Moved=1"
    if defined Project if /I not "!BuiltWith!"=="%EngineDirectory%" set "Moved=1"
    if "!Moved!"=="1" (
        echo The build files were made in another folder; configuring again.
        rmdir /s /q "%BuildDirectory%"
    )
)

if not exist "%BuildDirectory%\build.ninja" (
    if defined Project (
        cmake -S "%SourceDirectory%" -B "%BuildDirectory%" -G Ninja -DCMAKE_BUILD_TYPE=%Configuration% -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_EXPORT_COMPILE_COMMANDS=ON "-DENGINE_DIR=%EngineDirectory%" || exit /b 1
    ) else (
        cmake -S "%SourceDirectory%" -B "%BuildDirectory%" -G Ninja -DCMAKE_BUILD_TYPE=%Configuration% -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_EXPORT_COMPILE_COMMANDS=ON || exit /b 1
    )
)

if defined Target (
    cmake --build "%BuildDirectory%" --target "%Target%" || exit /b 1
) else (
    cmake --build "%BuildDirectory%" || exit /b 1
)

if "%RunTests%"=="1" (
    ctest --test-dir "%BuildDirectory%" --output-on-failure || exit /b 1
)

if "%RunProgram%"=="1" (
    "%Program%"
)

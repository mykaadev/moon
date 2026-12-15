@echo off
rem Builds the engine, or a game project that uses it, on Windows
rem Needs GCC 16.2 or newer, CMake 3.30 or newer and Ninja. When they are not on PATH, the
rem first build downloads a pinned, portable toolchain (WinLibs: GCC, CMake and Ninja in one
rem archive) into Engine\Intermediate\Toolchain and uses it from there; nothing is installed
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

call :SetupToolchain || exit /b 1

if not exist "%BuildDirectory%\build.ninja" (
    if defined Project (
        cmake -S "%SourceDirectory%" -B "%BuildDirectory%" -G Ninja -DCMAKE_BUILD_TYPE=%Configuration% -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_EXPORT_COMPILE_COMMANDS=ON !ToolchainArguments! "-DENGINE_DIR=%EngineDirectory%" || exit /b 1
    ) else (
        cmake -S "%SourceDirectory%" -B "%BuildDirectory%" -G Ninja -DCMAKE_BUILD_TYPE=%Configuration% -DCMAKE_C_COMPILER=gcc -DCMAKE_CXX_COMPILER=g++ -DCMAKE_EXPORT_COMPILE_COMMANDS=ON !ToolchainArguments! || exit /b 1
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
exit /b

rem --- Toolchain ----------------------------------------------------------------------------
rem The pinned toolchain. To upgrade it: pick a newer x86_64 posix-seh UCRT .zip from
rem https://github.com/brechtsanders/winlibs_mingw/releases, set its URL and SHA256 (shown on
rem the release page), and give it a new name, so machines download it again
:SetupToolchain
set "ToolchainName=winlibs-gcc-16.2.0-ucrt-r3"
set "ToolchainUrl=https://github.com/brechtsanders/winlibs_mingw/releases/download/16.2.0posix-23.1.3-14.0.0-ucrt-r3/winlibs-x86_64-posix-seh-gcc-16.2.0-mingw-w64ucrt-14.0.0-r3.zip"
set "ToolchainHash=3c69305081e4a647144339a936244fcf7d3d9e558319e1ad7be2cd2886d4b6a1"
set "ToolchainRoot=%EngineDirectory%\Intermediate\Toolchain"
set "ToolchainDirectory=%ToolchainRoot%\%ToolchainName%"
set "ToolchainBin=%ToolchainDirectory%\mingw64\bin"
set "ToolchainArguments="

rem The downloaded toolchain, when it is there. Its CMake does not read the Windows
rem certificate store, so its downloads check servers against the bundle it ships
if exist "%ToolchainBin%\g++.exe" goto UseDownloadedToolchain

rem Tools already on PATH, when they are new enough
call :HasToolsOnPath && exit /b 0

echo GCC 16.2+, CMake 3.30+ or Ninja is not on PATH.
echo Downloading the engine's toolchain once, about 270 MB, into:
echo   %ToolchainDirectory%
if not exist "%ToolchainRoot%" mkdir "%ToolchainRoot%"
set "Archive=%ToolchainRoot%\%ToolchainName%.zip"
set "Partial=%ToolchainDirectory%.partial"

rem An archive left by an earlier run is kept when its hash is right
call :CheckHash "%Archive%" %ToolchainHash% || (
    curl.exe -L --fail --retry 3 --progress-bar -o "%Archive%" "%ToolchainUrl%" || goto ToolchainFailed
    call :CheckHash "%Archive%" %ToolchainHash% || (
        echo The downloaded toolchain's SHA256 does not match. 1>&2
        del /q "%Archive%"
        goto ToolchainFailed
    )
)

echo Extracting the toolchain...
if exist "%Partial%" rmdir /s /q "%Partial%"
mkdir "%Partial%"
tar -xf "%Archive%" -C "%Partial%" || goto ToolchainFailed
if not exist "%Partial%\mingw64\bin\g++.exe" (
    echo The toolchain archive has no mingw64\bin\g++.exe. 1>&2
    goto ToolchainFailed
)
move "%Partial%" "%ToolchainDirectory%" >nul || goto ToolchainFailed
del /q "%Archive%"
echo Toolchain ready.

:UseDownloadedToolchain
set "PATH=%ToolchainBin%;%PATH%"
set "CertificateBundle=%ToolchainBin:\=/%/curl-ca-bundle.crt"
set "ToolchainArguments="-DCMAKE_TLS_CAINFO=%CertificateBundle%""
exit /b 0

:ToolchainFailed
echo. 1>&2
echo Could not set up the toolchain. Check the network and run the build again, or install 1>&2
echo GCC 16.2+, CMake 3.30+ and Ninja yourself and put them on PATH, for example from MSYS2: 1>&2
echo   pacman -S mingw-w64-ucrt-x86_64-gcc mingw-w64-ucrt-x86_64-cmake mingw-w64-ucrt-x86_64-ninja 1>&2
exit /b 1

rem Succeeds when g++ 16.2+, cmake 3.30+ and ninja are all on PATH
:HasToolsOnPath
where g++ >nul 2>nul || exit /b 1
where cmake >nul 2>nul || exit /b 1
where ninja >nul 2>nul || exit /b 1
set "Version="
for /f %%V in ('g++ -dumpfullversion 2^>nul') do set "Version=%%V"
call :VersionAtLeast "!Version!" 16 2 || exit /b 1
set "Version="
for /f "tokens=3" %%V in ('cmake --version 2^>nul ^| findstr /b /c:"cmake version"') do set "Version=%%V"
call :VersionAtLeast "!Version!" 3 30 || exit /b 1
exit /b 0

rem Succeeds when the version "major.minor[...]" is at least <major>.<minor>
:VersionAtLeast
set "Major=0"
set "Minor=0"
for /f "tokens=1,2 delims=.-" %%A in ("%~1") do (
    set "Major=%%A"
    if not "%%B"=="" set "Minor=%%B"
)
if !Major! GTR %2 exit /b 0
if !Major! EQU %2 if !Minor! GEQ %3 exit /b 0
exit /b 1

rem Succeeds when the file exists and has the SHA256 given
:CheckHash
if not exist "%~1" exit /b 1
set "FileHash="
for /f "skip=1 delims=" %%H in ('certutil -hashfile "%~1" SHA256') do if not defined FileHash set "FileHash=%%H"
set "FileHash=!FileHash: =!"
if /I "!FileHash!"=="%~2" exit /b 0
exit /b 1

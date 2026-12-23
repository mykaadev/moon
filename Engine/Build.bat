@echo off
rem Builds the engine, or a game project that uses it
rem
rem   Engine\Build.bat [Debug|Development|Shipping] [--project <folder or .project file>] [--target <name>]
rem                    [--test] [--only <part of a name>] [--run] [--clean] [--files]
rem
rem   --project   builds that project; without it, the engine and its Launcher
rem   --target    builds one program only, such as MoonEditor
rem   --test      runs the tests; --only runs those whose name holds the text
rem   --run       starts the game or the Launcher
rem   --clean     deletes what earlier builds of this configuration made first
rem   --files     only writes the solution
rem
rem The work is done by Source\Programs\MoonBuild, a C# program that this file compiles when it changed. It needs
rem Clang 23 with LLD, Ninja and the .NET 10 SDK. Those that are missing are downloaded once, checked, and put in
rem Engine\Intermediate\Toolchain; nothing is installed
rem
rem Without delayed expansion, which would take each "!" out of the folders of the engine and of a project
setlocal

set "EngineDirectory=%~dp0"
set "EngineDirectory=%EngineDirectory:~0,-1%"
set "ToolchainRoot=%EngineDirectory%\Intermediate\Toolchain"
set "Tool=%EngineDirectory%\Intermediate\MoonBuild\MoonBuild.dll"
set "DOTNET_CLI_TELEMETRY_OPTOUT=1"
set "DOTNET_NOLOGO=1"
set "DOTNET_SKIP_FIRST_TIME_EXPERIENCE=1"

call :FindCompiler || exit /b 1
call :FindDotNet || exit /b 1

if not exist "%Tool%" call :CompileTool || exit /b 1
"%DotNet%" "%Tool%" %*
set "Result=%errorlevel%"

rem The tool says 99 when its own code changed
if not "%Result%"=="99" exit /b %Result%
call :CompileTool || exit /b 1
"%DotNet%" "%Tool%" %*
exit /b %errorlevel%

:CompileTool
echo Compiling the build tool...
"%DotNet%" build "%EngineDirectory%\Source\Programs\MoonBuild" -c Release -v q --nologo -clp:ErrorsOnly || exit /b 1
exit /b 0

rem --- The compiler ---------------------------------------------------------------------------
rem WinLibs with LLVM: Clang, LLD, the C++ library, debuggers and Ninja in one archive. For a newer one,
rem take an x86_64 posix-seh UCRT LLVM .zip from https://github.com/brechtsanders/winlibs_mingw/releases
rem with its SHA256, and give it a new name
:FindCompiler
set "Name=winlibs-gcc-16.2.0-llvm-23.1.3-ucrt-r3"
if exist "%ToolchainRoot%\%Name%\mingw64\bin\clang++.exe" goto UseCompiler
call :HasCompiler && exit /b 0
call :Download %Name% "the C++ compiler, about 400 MB" SHA256 1f04e482797dc5f71fe2875cf2b743bfb9f5fd1de0955fdd3118438c0432ba5f "https://github.com/brechtsanders/winlibs_mingw/releases/download/16.2.0posix-23.1.3-14.0.0-ucrt-r3/winlibs-x86_64-posix-seh-gcc-16.2.0-llvm-23.1.3-mingw-w64ucrt-14.0.0-r3.zip" || exit /b 1
:UseCompiler
set "PATH=%ToolchainRoot%\%Name%\mingw64\bin;%PATH%"
exit /b 0

rem Succeeds when clang++ 23 or newer, ld.lld, llvm-ar and ninja are on PATH
:HasCompiler
where clang++ >nul 2>nul || exit /b 1
where ld.lld >nul 2>nul || exit /b 1
where llvm-ar >nul 2>nul || exit /b 1
where ninja >nul 2>nul || exit /b 1
for /f "tokens=1 delims=." %%A in ('clang++ -dumpversion 2^>nul') do (
    if %%A GEQ 23 exit /b 0
)
exit /b 1

rem --- .NET -----------------------------------------------------------------------------------
rem For a newer one, see https://dotnet.microsoft.com/download/dotnet/10.0
:FindDotNet
for /d %%D in ("%ToolchainRoot%\dotnet-10*") do if exist "%%D\dotnet.exe" (
    set "DotNet=%%D\dotnet.exe"
    set "DOTNET_ROOT=%%D"
    exit /b 0
)
set "DotNet=dotnet"
where dotnet >nul 2>nul && dotnet --list-sdks 2>nul | findstr /b "10\." >nul && exit /b 0
set "Name=dotnet-10.0.405"
call :Download %Name% "the .NET kit, about 290 MB" SHA512 0f6f74b00a3a610520f722ae54ef00fdd5039df797eae23f42ed705a0d7d156759ca4aedbf888f5039d60d75e9a547e330e03e3f73a567a06c519fb09237c282 "https://builds.dotnet.microsoft.com/dotnet/Sdk/10.0.405/dotnet-sdk-10.0.405-win-x64.zip" || exit /b 1
set "DotNet=%ToolchainRoot%\%Name%\dotnet.exe"
set "DOTNET_ROOT=%ToolchainRoot%\%Name%"
exit /b 0

rem Gets an archive once, checks it, and unpacks it: <name> <what it is> <kind of hash> <hash> <address>
rem Windows' own curl and tar: GNU tar of Git or MSYS2 reads "E:" as a network host
:Download
set "Archive=%ToolchainRoot%\%~1.zip"
set "Partial=%ToolchainRoot%\%~1.partial"
if not exist "%ToolchainRoot%" mkdir "%ToolchainRoot%"
call :CheckHash "%Archive%" %3 %4 || (
    echo Downloading %~2, once.
    "%SystemRoot%\System32\curl.exe" -L --fail --retry 3 --progress-bar -o "%Archive%" "%~5" || goto DownloadFailed
    call :CheckHash "%Archive%" %3 %4 || (
        echo The file that arrived is not the one the engine knows. 1>&2
        del /q "%Archive%"
        goto DownloadFailed
    )
)
echo Unpacking...
if exist "%Partial%" rmdir /s /q "%Partial%"
mkdir "%Partial%"
"%SystemRoot%\System32\tar.exe" -xf "%Archive%" -C "%Partial%" || goto DownloadFailed
move "%Partial%" "%ToolchainRoot%\%~1" >nul || goto DownloadFailed
del /q "%Archive%"
exit /b 0

:DownloadFailed
echo Could not get %~2. Check the network, then build again. 1>&2
exit /b 1

rem Succeeds when the file exists and has the hash: <file> <kind of hash> <hash>
:CheckHash
if not exist "%~1" exit /b 1
set "FileHash="
for /f "skip=1 delims=" %%H in ('certutil -hashfile "%~1" %2') do if not defined FileHash set "FileHash=%%H"
set "FileHash=%FileHash: =%"
if /I "%FileHash%"=="%~3" exit /b 0
exit /b 1

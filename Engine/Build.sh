#!/usr/bin/env bash
# Builds the engine, or a game project that uses it

set -euo pipefail

EngineDirectory="$(cd "$(dirname "${BASH_SOURCE[0]}")" && pwd)"

Usage()
{
    cat <<'EOF'
Usage: Engine/Build.sh [Debug|Development|Shipping] [--project <path>] [--target <name>] [--test] [--run] [--clean]

Without --project, builds the engine: its libraries, the Launcher and the engine tests.
With --project, builds that game project (a .project file or the folder holding one).

  Engine/Build.sh                                  Development build of the engine
  Engine/Build.sh Debug --test                     Debug build, then run the engine tests
  Engine/Build.sh --run                            build only the Launcher, then open it
  Engine/Build.sh --project Projects/Sandbox       build the Sandbox game
  Engine/Build.sh Debug --project Projects/Sandbox --run
  Engine/Build.sh Debug --clean                    delete that configuration's build files and programs first
  Engine/Build.sh --project Projects/Sandbox --target SandboxGame
                                                   build only the game, not its editor or tests

Debug builds turn on AddressSanitizer and UndefinedBehaviorSanitizer.
Build files go to <root>/Intermediate/<Configuration>; programs to <root>/Binaries/<Configuration>,
where <root> is the Engine folder or the project folder.
EOF
}

Configuration="Development"
Project=""
Target=""
RunTests=0
RunProgram=0
Clean=0

while [[ $# -gt 0 ]]; do
    case "$1" in
        Debug|Development|Shipping) Configuration="$1" ;;
        --project) shift; Project="${1:-}" ;;
        --project=*) Project="${1#--project=}" ;;
        --target) shift; Target="${1:-}" ;;
        --target=*) Target="${1#--target=}" ;;
        --test) RunTests=1 ;;
        --run) RunProgram=1 ;;
        --clean) Clean=1 ;;
        -h|--help) Usage; exit 0 ;;
        *) echo "Unknown argument '$1'." >&2; Usage >&2; exit 1 ;;
    esac
    shift
done

ExtraArguments=()

if [[ -n "$Project" ]]; then
    if [[ -f "$Project" ]]; then
        ProjectFile="$(cd "$(dirname "$Project")" && pwd)/$(basename "$Project")"
    elif [[ -d "$Project" ]]; then
        shopt -s nullglob
        Candidates=("$Project"/*.project)
        shopt -u nullglob
        if [[ ${#Candidates[@]} -ne 1 ]]; then
            echo "Expected exactly one .project file in '$Project', found ${#Candidates[@]}." >&2
            exit 1
        fi
        ProjectFile="$(cd "$Project" && pwd)/$(basename "${Candidates[0]}")"
    else
        echo "'$Project' is neither a .project file nor a folder." >&2
        exit 1
    fi

    SourceDirectory="$(dirname "$ProjectFile")"
    ProjectName="$(basename "$ProjectFile" .project)"
    Program="$SourceDirectory/Binaries/$Configuration/$ProjectName"
    ProgramTarget="${ProjectName}Game"
    ExtraArguments+=("-DENGINE_DIR=$EngineDirectory")
else
    SourceDirectory="$EngineDirectory"
    Program="$EngineDirectory/Binaries/$Configuration/Launcher"
    ProgramTarget="Launcher"
fi

BuildDirectory="$SourceDirectory/Intermediate/$Configuration"

# Starting a program without tests builds only that program
if [[ $RunProgram == 1 && $RunTests == 0 && -z "$Target" ]]; then
    Target="$ProgramTarget"
fi

if [[ $Clean == 1 ]]; then
    rm -rf "$BuildDirectory" "$SourceDirectory/Binaries/$Configuration"
fi

# Build files made in another folder, before the project or the engine moved, start over
Cache="$BuildDirectory/CMakeCache.txt"
if [[ -f "$Cache" ]]; then
    BuiltFrom="$(sed -n 's/^CMAKE_HOME_DIRECTORY:INTERNAL=//p' "$Cache")"
    BuiltWith="$(sed -n 's/^ENGINE_DIR:[A-Z]*=//p' "$Cache")"
    if [[ "$BuiltFrom" != "$SourceDirectory" || ( -n "$Project" && "$BuiltWith" != "$EngineDirectory" ) ]]; then
        echo "The build files were made in another folder; configuring again."
        rm -rf "$BuildDirectory"
    fi
fi

# Configure only the first time; afterwards the build re-runs CMake when needed
if [[ ! -f "$BuildDirectory/build.ninja" ]]; then
    cmake -S "$SourceDirectory" -B "$BuildDirectory" -G Ninja \
        -DCMAKE_BUILD_TYPE="$Configuration" \
        -DCMAKE_C_COMPILER=gcc \
        -DCMAKE_CXX_COMPILER=g++ \
        -DCMAKE_EXPORT_COMPILE_COMMANDS=ON \
        "${ExtraArguments[@]}"
fi

if [[ -n "$Target" ]]; then
    cmake --build "$BuildDirectory" --target "$Target"
else
    cmake --build "$BuildDirectory"
fi

if [[ $RunTests == 1 ]]; then
    ctest --test-dir "$BuildDirectory" --output-on-failure
fi

if [[ $RunProgram == 1 ]]; then
    exec "$Program"
fi

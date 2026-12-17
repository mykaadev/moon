# Build settings shared by the engine and every game project: compiler requirements,
# build configurations, output folders and the flags all engine code compiles with

include_guard(GLOBAL)

if(CMAKE_SOURCE_DIR STREQUAL CMAKE_BINARY_DIR)
    message(FATAL_ERROR "Do not build inside the source folder. Use Engine/Build.sh, Engine\\Build.bat or a CMake preset.")
endif()

# --- Compiler ---------------------------------------------------------------------
# C++26 static reflection needs GCC 16.2 or newer

if(NOT CMAKE_CXX_COMPILER_ID STREQUAL "GNU" OR CMAKE_CXX_COMPILER_VERSION VERSION_LESS 16.2)
    message(FATAL_ERROR
        "The engine needs GCC 16.2 or newer for C++26 reflection, but this build uses "
        "${CMAKE_CXX_COMPILER_ID} ${CMAKE_CXX_COMPILER_VERSION}.\n"
        "Build with Engine/Build.sh, Engine\\Build.bat or a CMake preset; they select GCC.")
endif()

set(CMAKE_CXX_STANDARD 26)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)
set(CMAKE_COLOR_DIAGNOSTICS ON)

# No C++ modules or `import std`, so skip the dependency-scanning step for them
set(CMAKE_CXX_SCAN_FOR_MODULES OFF)
set(CMAKE_CXX_MODULE_STD OFF)

# Reuse earlier compile results when nothing changed
find_program(ENGINE_CCACHE ccache)
if(ENGINE_CCACHE)
    set(CMAKE_C_COMPILER_LAUNCHER "${ENGINE_CCACHE}")
    set(CMAKE_CXX_COMPILER_LAUNCHER "${ENGINE_CCACHE}")
endif()

# --- Build configurations -----------------------------------------------------------
#   Debug        no optimization, full debug info, sanitizers, checks on
#   Development  optimized with debug info, checks on
#   Shipping     optimized, checks compiled out

set(ENGINE_CONFIGURATIONS Debug Development Shipping)

get_property(ENGINE_MULTI_CONFIG GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(ENGINE_MULTI_CONFIG)
    set(CMAKE_CONFIGURATION_TYPES ${ENGINE_CONFIGURATIONS} CACHE STRING "Build configurations" FORCE)
else()
    if(NOT CMAKE_BUILD_TYPE)
        set(CMAKE_BUILD_TYPE Development CACHE STRING "Build configuration" FORCE)
    endif()
    if(NOT CMAKE_BUILD_TYPE IN_LIST ENGINE_CONFIGURATIONS)
        message(FATAL_ERROR
            "Unknown build configuration '${CMAKE_BUILD_TYPE}'. Use one of: ${ENGINE_CONFIGURATIONS}.")
    endif()
    set_property(CACHE CMAKE_BUILD_TYPE PROPERTY STRINGS ${ENGINE_CONFIGURATIONS})
endif()

# Debug keeps CMake's default Debug flags. Third-party libraries use these too
foreach(Language C CXX)
    set(CMAKE_${Language}_FLAGS_DEVELOPMENT "-O2 -g")
    set(CMAKE_${Language}_FLAGS_SHIPPING "-O2 -DNDEBUG")
endforeach()

# Executables go to Binaries/<Configuration> next to the top-level CMakeLists.txt:
# Engine/Binaries/... for engine builds, <Project>/Binaries/... for game builds
set(CMAKE_RUNTIME_OUTPUT_DIRECTORY "${CMAKE_SOURCE_DIR}/Binaries/$<CONFIG>")

# --- Flags for engine and project code ------------------------------------------------
# Every engine module, program, project module and test links this target
# Third-party libraries do not
# -ffp-contract=off: a product and a sum are never joined into one step, which some processors
# do by default and which rounds another way, so a replay would differ between computers
# -ftrivial-auto-var-init=zero: a local variable of a C struct, such as VkSubmitInfo2 Info, starts
# as zero. Members, and a variable that the function returns by name, are not covered, so they get
# their value where declared; the Engine.Initializers test checks the returned ones

add_library(EngineSettings INTERFACE)

target_compile_options(EngineSettings INTERFACE
    "$<$<COMPILE_LANGUAGE:CXX>:-freflection>"
    -ffp-contract=off
    -ftrivial-auto-var-init=zero
    -Wall
    -Wextra
    -Wshadow
)

# The build configuration, and the engine's version as "major.minor" for people
target_compile_definitions(EngineSettings INTERFACE
    ENGINE_BUILD_DEBUG=$<CONFIG:Debug>
    ENGINE_BUILD_DEVELOPMENT=$<CONFIG:Development>
    ENGINE_BUILD_SHIPPING=$<CONFIG:Shipping>
    ENGINE_VERSION_TEXT="${Engine_VERSION_MAJOR}.${Engine_VERSION_MINOR}"
)

# AddressSanitizer and UndefinedBehaviorSanitizer stop the program at the exact line of a
# memory or undefined-behavior bug. Debug only; MinGW does not support them
option(ENGINE_SANITIZERS "Use AddressSanitizer and UndefinedBehaviorSanitizer in Debug builds" ON)
if(ENGINE_SANITIZERS AND NOT WIN32)
    set(ENGINE_SANITIZER_FLAGS
        -fsanitize=address
        -fsanitize=undefined
        -fno-sanitize-recover=undefined
    )
    target_compile_options(EngineSettings INTERFACE
        "$<$<CONFIG:Debug>:${ENGINE_SANITIZER_FLAGS};-fno-omit-frame-pointer>")
    target_link_options(EngineSettings INTERFACE
        "$<$<CONFIG:Debug>:${ENGINE_SANITIZER_FLAGS}>")
endif()

# A faster linker when one is installed, mold else lld, for every build but Shipping, which
# keeps the default linker
find_program(ENGINE_MOLD mold)
find_program(ENGINE_LLD ld.lld)
if(ENGINE_MOLD)
    target_link_options(EngineSettings INTERFACE "$<$<NOT:$<CONFIG:Shipping>>:-fuse-ld=mold>")
elseif(ENGINE_LLD)
    # lld writes the program through a memory map by default; some file systems (the Linux NTFS
    # driver among them) stall for minutes extending a large mapped file, so it writes it plainly
    target_link_options(EngineSettings INTERFACE "$<$<NOT:$<CONFIG:Shipping>>:-fuse-ld=lld>"
        "$<$<NOT:$<CONFIG:Shipping>>:-Wl,--no-mmap-output-file>" "$<$<CONFIG:Development>:-Wl,--warn-backrefs>")
endif()

# On Windows the GCC runtime (libstdc++, libgcc and winpthread) goes inside each program, so
# programs start from Explorer, and on a player's machine, without MinGW's DLLs next to them
if(MINGW)
    target_link_options(EngineSettings INTERFACE -static)
endif()

# Thin static libraries: an archive lists its object files instead of copying them, so making
# one writes a few kilobytes, not the objects again
foreach(Language IN ITEMS C CXX)
    set(CMAKE_${Language}_ARCHIVE_CREATE "<CMAKE_AR> qc --thin <TARGET> <LINK_FLAGS> <OBJECTS>")
    set(CMAKE_${Language}_ARCHIVE_APPEND "<CMAKE_AR> q --thin <TARGET> <LINK_FLAGS> <OBJECTS>")
endforeach()

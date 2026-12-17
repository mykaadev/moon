# The build vocabulary for engine and game code
#
#   engine_module(Name [TYPE Editor] PUBLIC_DEPS ... PRIVATE_DEPS ... TEST_DEPS ... LINUX_DEPS ... WINDOWS_DEPS ...)
#       A static library made of every file under the module's Public/ and Private/
#       folders. Public/ headers are visible to modules that depend on it; Private/ ones
#       are not. Files under Private/Developer/ are left out of Shipping builds. A Tests/
#       folder, when present, becomes a <Name>Tests executable, which also links TEST_DEPS,
#       such as Authoring's content checks. TYPE Editor makes a tools-only module: it is
#       linked into every editor and command-line tool, never into a game, and only
#       another TYPE Editor module, editor or command-line tool may depend on it; a game's
#       ENGINE list and a program's DEPS may not name it
#
#   engine_program(Name DEPS ... LINUX_DEPS ... WINDOWS_DEPS ... SMOKE_TEST_ARGUMENTS ...)
#       An executable made of every file under the program's Private/ folder. With
#       SMOKE_TEST_ARGUMENTS, a test runs the program with those arguments and an
#       invisible window
#
#   engine_project(Name ENGINE ...)
#       A game project: adds every folder Source/<Module> that holds a CMakeLists.txt as a
#       module, and builds the game executable <Name> from the engine's game program plus
#       those modules. Its TYPE Editor modules go only into its editor and command-line
#       tool. ENGINE names extra engine modules to link
#
# A module with startup code has a Private/M<Name>Module.cpp. Each executable
# gets a generated list of the modules it links, in dependency order, which the program
# registers and starts
#
#   engine_register_dependency(ShortName Target)
#       Gives a third-party CMake target a short name for dependency lists
#
# Every program and game executable gets ThirdPartyNotices.txt next to it: the license
# texts of the third-party code inside it, which those licenses require to travel with
# the program
#
# Dependencies are written by short name: modules by their module name, third-party
# libraries by their registered name. Unknown names are reported once the whole build
# has been read

include_guard(GLOBAL)

get_filename_component(ENGINE_DIR "${CMAKE_CURRENT_LIST_DIR}/.." ABSOLUTE)
set(ENGINE_CMAKE_DIR "${CMAKE_CURRENT_LIST_DIR}")

# Compiles Slang shaders to SPIR-V while building, and embeds each in a header that Target's
# code includes as "Shaders/<Name>.spv.h", with its words in the array <Name>Spirv. Beside it,
# "Shaders/<Name>.layout.h" lists where the shader places the fields of its structs, in the
# array <Name>Layout. Modules a shader imports are tracked, so changing one compiles it again
#   engine_shaders(Rendering "${CMAKE_CURRENT_SOURCE_DIR}/Shaders/Sprite.slang")
function(engine_shaders Target)
    set(OutputDirectory "${CMAKE_BINARY_DIR}/Generated/Shaders")
    set(Headers "")
    foreach(Source IN LISTS ARGN)
        get_filename_component(Name "${Source}" NAME_WE)
        set(Spirv "${OutputDirectory}/${Name}.spv")
        set(Header "${OutputDirectory}/${Name}.spv.h")
        set(Reflection "${OutputDirectory}/${Name}.json")
        set(Layout "${OutputDirectory}/${Name}.layout.h")
        add_custom_command(
            OUTPUT "${Spirv}" "${Header}" "${Layout}"
            COMMAND "${ENGINE_SLANGC}" "${Source}" -target spirv -fvk-use-entrypoint-name -O2 -o "${Spirv}" -reflection-json "${Reflection}" -depfile "${Spirv}.d"
            COMMAND "${CMAKE_COMMAND}" -DInput=${Spirv} -DOutput=${Header} -DName=${Name}Spirv -P "${ENGINE_CMAKE_DIR}/EmbedSpirv.cmake"
            COMMAND "${CMAKE_COMMAND}" -DInput=${Reflection} -DOutput=${Layout} -DName=${Name}Layout -P "${ENGINE_CMAKE_DIR}/ShaderLayout.cmake"
            DEPENDS "${Source}" "${ENGINE_CMAKE_DIR}/EmbedSpirv.cmake" "${ENGINE_CMAKE_DIR}/ShaderLayout.cmake"
            DEPFILE "${Spirv}.d"
            COMMENT "Compiling the shader ${Name}"
            VERBATIM)
        list(APPEND Headers "${Header}" "${Layout}")
    endforeach()
    target_sources(${Target} PRIVATE ${Headers})
    target_include_directories(${Target} PRIVATE "${CMAKE_BINARY_DIR}/Generated")

    # Outside Shipping, the program compiles changed shaders again while it runs
    list(GET ARGN 0 FirstSource)
    get_filename_component(ShaderDirectory "${FirstSource}" DIRECTORY)
    target_compile_definitions(${Target} PRIVATE
        "$<$<NOT:$<CONFIG:Shipping>>:ENGINE_SHADER_DIRECTORY=\"${ShaderDirectory}\">"
        "$<$<NOT:$<CONFIG:Shipping>>:ENGINE_SHADER_COMPILER=\"${ENGINE_SLANGC}\">")
endfunction()

function(engine_register_dependency ShortName Target)
    set_property(GLOBAL PROPERTY ENGINE_DEPENDENCY_${ShortName} "${Target}")
    _engine_reserve_name(${ShortName})
    if(NOT Target MATCHES "::")
        _engine_reserve_name(${Target})
    endif()
endfunction()

# Adds Name to the names a project may not take, when the engine itself defines it: a project's
# gameplay module takes the project's name, so it may not repeat an engine target. A project
# build's own modules land here too and are left out
function(_engine_reserve_name Name)
    cmake_path(IS_PREFIX ENGINE_DIR "${CMAKE_CURRENT_LIST_DIR}" NORMALIZE IsEngineName)
    if(IsEngineName)
        set_property(GLOBAL APPEND PROPERTY ENGINE_RESERVED_NAMES ${Name})
    endif()
endfunction()

# Once the whole build has been read, writes the reserved names, sorted, as the Projects module's
# FProjects::GetReservedNames. The engine's CMake project and its flags target are reserved too
function(_engine_write_reserved_names)
    if(NOT TARGET Projects)
        return()
    endif()
    get_property(Names GLOBAL PROPERTY ENGINE_RESERVED_NAMES)
    list(APPEND Names Engine EngineSettings)
    list(REMOVE_DUPLICATES Names)
    list(SORT Names CASE INSENSITIVE)
    set(Quoted "")
    foreach(Name IN LISTS Names)
        string(APPEND Quoted "        \"${Name}\",\n")
    endforeach()
    set(Text "// Generated file. Changes are overwritten on the next build.\n\n#include \"Projects/Library/FProjects.h\"\n\nTArrayView<const FStringView> FProjects::GetReservedNames()\n{\n    static constexpr FStringView Names[] = {\n${Quoted}    };\n    return Names;\n}\n")
    get_target_property(Directory Projects BINARY_DIR)
    set(File "${Directory}/Generated/ProjectsReservedNames.cpp")
    file(WRITE "${File}.new" "${Text}")
    file(COPY_FILE "${File}.new" "${File}" ONLY_IF_DIFFERENT)
    file(REMOVE "${File}.new")
    target_sources(Projects PRIVATE "${File}")
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _engine_write_reserved_names)

# Gives Target, an executable that links the UI module, its preset layouts as
# FUILayouts::GetPresetFiles, in Generated/<Target>LayoutPresets.cpp. Presets are the .toml files
# in the Config/Layouts folder of Target and of each module in Modules; a new file configures again
function(_engine_write_layout_presets Target Modules)
    set(Arrays "")
    set(Entries "")
    set(Index 0)
    foreach(Owner IN LISTS Target Modules)
        get_property(Directory GLOBAL PROPERTY ENGINE_SOURCE_DIR_${Owner})
        if(NOT Directory)
            continue()
        endif()
        file(GLOB Files CONFIGURE_DEPENDS "${Directory}/Config/Layouts/*.toml")
        list(SORT Files)
        foreach(File IN LISTS Files)
            get_filename_component(FileName "${File}" NAME)
            string(APPEND Arrays "static constexpr unsigned char LayoutPreset${Index}[] = {\n#embed \"${File}\"\n};\n\n")
            string(APPEND Entries "        {\"${Owner}/Config/Layouts/${FileName}\", FStringView(reinterpret_cast<const char*>(LayoutPreset${Index}), sizeof(LayoutPreset${Index}))},\n")
            math(EXPR Index "${Index} + 1")
        endforeach()
    endforeach()
    set(Text "// Generated file. Changes are overwritten on the next build.\n\n#include \"UI/Library/FUILayouts.h\"\n\n${Arrays}TArrayView<const FUILayouts::FPresetFile> FUILayouts::GetPresetFiles()\n{\n    static const FPresetFile Files[] = {\n${Entries}    };\n    return Files;\n}\n")
    get_target_property(BinaryDirectory ${Target} BINARY_DIR)
    set(Output "${BinaryDirectory}/Generated/${Target}LayoutPresets.cpp")
    file(WRITE "${Output}.new" "${Text}")
    file(COPY_FILE "${Output}.new" "${Output}" ONLY_IF_DIFFERENT)
    file(REMOVE "${Output}.new")
    target_sources(${Target} PRIVATE "${Output}")
endfunction()

# Turns short dependency names into CMake targets. Names that are not registered
# third-party libraries must be modules; that is checked at the end of configuration
function(_engine_resolve_dependencies OutVariable Requester)
    set(Resolved "")
    foreach(Dependency IN LISTS ARGN)
        get_property(Target GLOBAL PROPERTY ENGINE_DEPENDENCY_${Dependency})
        if(NOT Target)
            set(Target "${Dependency}")
            set_property(GLOBAL APPEND PROPERTY ENGINE_PENDING_CHECKS "${Requester}|${Dependency}")
        endif()
        list(APPEND Resolved "${Target}")
    endforeach()
    set(${OutVariable} ${Resolved} PARENT_SCOPE)
endfunction()

function(_engine_check_dependencies)
    get_property(Checks GLOBAL PROPERTY ENGINE_PENDING_CHECKS)
    get_property(EditorModules GLOBAL PROPERTY ENGINE_EDITOR_MODULES)
    get_property(EditorPrograms GLOBAL PROPERTY ENGINE_EDITOR_PROGRAMS)
    foreach(Check IN LISTS Checks)
        string(REPLACE "|" ";" Parts "${Check}")
        list(GET Parts 0 Requester)
        list(GET Parts 1 Dependency)
        if(NOT TARGET "${Dependency}")
            message(SEND_ERROR
                "'${Requester}' depends on '${Dependency}', which is neither a module nor a "
                "registered third-party library. Check the spelling.")
        elseif(Dependency IN_LIST EditorModules AND NOT Requester IN_LIST EditorModules AND NOT Requester IN_LIST EditorPrograms)
            message(SEND_ERROR
                "'${Requester}' depends on '${Dependency}', a TYPE Editor module that only "
                "editors and command-line tools link. Make '${Requester}' TYPE Editor, or "
                "move what it needs into a runtime module.")
        endif()
    endforeach()
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _engine_check_dependencies)

# Platform-specific dependencies for the platform being built
function(_engine_platform_dependencies OutVariable Requester LinuxDependencies WindowsDependencies)
    set(Resolved "")
    if(LINUX)
        _engine_resolve_dependencies(Resolved ${Requester} ${LinuxDependencies})
    elseif(WIN32)
        _engine_resolve_dependencies(Resolved ${Requester} ${WindowsDependencies})
    endif()
    set(${OutVariable} ${Resolved} PARENT_SCOPE)
endfunction()

# Registers a test that runs Command, with the given environment variables (NAME=value) added
# to the one every test gets: Debug builds check for leaks, except the known ones inside
# system libraries, and a shared cooked-data folder set in the shell is ignored
function(_engine_add_test Name)
    cmake_parse_arguments(PARSE_ARGV 1 Arg "" "" "COMMAND;ENVIRONMENT")
    add_test(NAME ${Name} COMMAND ${Arg_COMMAND})
    set(Environment "LSAN_OPTIONS=suppressions=${ENGINE_CMAKE_DIR}/LeakSanitizer.supp" "MOON_COOKED_DATA=" ${Arg_ENVIRONMENT})
    set_tests_properties(${Name} PROPERTIES ENVIRONMENT "${Environment}")
endfunction()

# Gives the executable Target the list of the modules it links, which the build writes once the
# whole build has been read: MModule::CreateLinked, in Generated/<Target>Modules.cpp
function(_engine_add_module_list Target)
    set_property(GLOBAL APPEND PROPERTY ENGINE_MODULE_LISTS "${Target}|${CMAKE_CURRENT_BINARY_DIR}/Generated/${Target}Modules.cpp")
endfunction()

# Appends Module to ENGINE_MODULE_ORDER after the modules it depends on, depth first in the
# order its engine_module line names them
function(_engine_order_module Module)
    get_property(Visited GLOBAL PROPERTY ENGINE_MODULE_VISITED)
    get_property(Modules GLOBAL PROPERTY ENGINE_MODULES)
    if(Module IN_LIST Visited OR NOT Module IN_LIST Modules)
        return()
    endif()
    set_property(GLOBAL APPEND PROPERTY ENGINE_MODULE_VISITED ${Module})
    get_property(Dependencies GLOBAL PROPERTY ENGINE_MODULE_DEPENDENCIES_${Module})
    foreach(Dependency IN LISTS Dependencies)
        _engine_order_module(${Dependency})
    endforeach()
    set_property(GLOBAL APPEND PROPERTY ENGINE_MODULE_ORDER ${Module})
endfunction()

# Gives every engine module that Target links, directly or through others, in dependency order
function(_engine_get_linked_modules OutVariable Target)
    set_property(GLOBAL PROPERTY ENGINE_MODULE_ORDER "")
    set_property(GLOBAL PROPERTY ENGINE_MODULE_VISITED "")
    get_target_property(Links ${Target} LINK_LIBRARIES)
    foreach(Link IN LISTS Links)
        _engine_order_module(${Link})
    endforeach()
    get_property(Ordered GLOBAL PROPERTY ENGINE_MODULE_ORDER)
    set(${OutVariable} ${Ordered} PARENT_SCOPE)
endfunction()

# Copies the Content folder Directory of Module to Content/<Module> next to the executables, for
# Target and every other program that links the module: one target copies it once, as with the
# notices. The folder is emptied first, so a file that was renamed or removed leaves no copy
function(_engine_ship_content Target Module Directory)
    set(CopyTarget ${Module}Content)
    if(NOT TARGET ${CopyTarget})
        set(Shipped "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/Content/${Module}")
        file(GLOB_RECURSE Files RELATIVE "${Directory}" CONFIGURE_DEPENDS "${Directory}/*")
        set(ListFile "${CMAKE_BINARY_DIR}/Generated/${Module}Content.txt")
        string(REPLACE ";" "\n" ListText "${Files}")
        file(WRITE "${ListFile}.new" "${ListText}\n")
        file(COPY_FILE "${ListFile}.new" "${ListFile}" ONLY_IF_DIFFERENT)
        file(REMOVE "${ListFile}.new")
        set(Sources ${Files})
        set(Copies ${Files})
        list(TRANSFORM Sources PREPEND "${Directory}/")
        list(TRANSFORM Copies PREPEND "${Shipped}/")
        add_custom_command(OUTPUT ${Copies}
            COMMAND ${CMAKE_COMMAND} -E rm -rf "${Shipped}"
            COMMAND ${CMAKE_COMMAND} -E copy_directory "${Directory}" "${Shipped}"
            DEPENDS ${Sources} "${ListFile}"
            COMMENT "Copying the content of ${Module}"
            VERBATIM)
        add_custom_target(${CopyTarget} DEPENDS ${Copies})
    endif()
    add_dependencies(${Target} ${CopyTarget})
endfunction()

# Gives in OutVariable the body of MModule::GetContentFolders for Target: a line for each module of
# its ContentTarget, or of its own without one, that has a Content folder. A Shipping build has
# no path of this machine: its files lie next to the executable
function(_engine_write_content_folders OutVariable Target Modules)
    get_target_property(ContentTarget ${Target} ENGINE_CONTENT_TARGET)
    if(ContentTarget)
        _engine_get_linked_modules(Modules ${ContentTarget})
    endif()
    set(Near "")
    set(Shipped "")
    foreach(Module IN LISTS Modules)
        get_property(SourceDirectory GLOBAL PROPERTY ENGINE_SOURCE_DIR_${Module})
        set(Directory "${SourceDirectory}/Content")
        file(GLOB Files CONFIGURE_DEPENDS "${Directory}/*")
        if(NOT Files)
            continue()
        endif()
        string(APPEND Near "    Folders.Add({\"${Module}\", \"${Directory}\"});\n")
        string(APPEND Shipped "    Folders.Add({\"${Module}\", \"Content/${Module}\"});\n")
        if(ENGINE_MULTI_CONFIG OR CMAKE_BUILD_TYPE STREQUAL "Shipping")
            _engine_ship_content(${Target} ${Module} "${Directory}")
        endif()
    endforeach()
    set(Body "    TArray<FModuleContent> Folders;\n")
    if(Near)
        string(APPEND Body "#if ENGINE_BUILD_SHIPPING\n${Shipped}#else\n${Near}#endif\n")
    endif()
    set(${OutVariable} "${Body}    return Folders;\n" PARENT_SCOPE)
endfunction()

# Writes each executable's list of modules: every module it links, directly or through others,
# that has startup code, in dependency order, and the Content folders of those that have one. An
# executable that does not link the Core module has no modules and gets no list; one that links
# the UI module also gets its preset layouts.
# The Engine.ModuleOrder test checks each list against the modules each module links, which
# Generated/ModuleOrder.cmake records
function(_engine_write_module_lists)
    get_property(Lists GLOBAL PROPERTY ENGINE_MODULE_LISTS)
    get_property(StartupModules GLOBAL PROPERTY ENGINE_STARTUP_MODULES)
    get_property(AllModules GLOBAL PROPERTY ENGINE_MODULES)
    set(OrderText "# Generated file. Changes are overwritten on the next build.\n\n")
    foreach(Module IN LISTS AllModules)
        get_target_property(ModuleLinks ${Module} LINK_LIBRARIES)
        set(LinkedModules "")
        foreach(Link IN LISTS ModuleLinks)
            if(Link IN_LIST AllModules)
                list(APPEND LinkedModules ${Link})
            endif()
        endforeach()
        string(APPEND OrderText "set(Links_${Module} \"${LinkedModules}\")\n")
    endforeach()
    set(CheckedLists "")
    foreach(Entry IN LISTS Lists)
        string(REPLACE "|" ";" Parts "${Entry}")
        list(GET Parts 0 Target)
        list(GET Parts 1 File)

        _engine_get_linked_modules(Ordered ${Target})
        if(NOT "Core" IN_LIST Ordered)
            continue()
        endif()

        set(Declarations "")
        set(Calls "")
        foreach(Module IN LISTS Ordered)
            if(Module IN_LIST StartupModules)
                string(APPEND Declarations "TUniquePtr<MModule> CreateModule${Module}();\n")
                string(APPEND Calls "    Modules.Add(CreateModule${Module}());\n    Modules.Last()->Name = \"${Module}\";\n")
            endif()
        endforeach()
        _engine_write_content_folders(ContentFolders ${Target} "${Ordered}")
        set(Text "// Generated file. Changes are overwritten on the next build.\n\n#include \"Modules/MModule.h\"\n\n${Declarations}\nTArray<TUniquePtr<MModule>> MModule::CreateLinked()\n{\n    TArray<TUniquePtr<MModule>> Modules;\n${Calls}    return Modules;\n}\n\nTArray<FModuleContent> MModule::GetContentFolders()\n{\n${ContentFolders}}\n")
        file(WRITE "${File}.new" "${Text}")
        file(COPY_FILE "${File}.new" "${File}" ONLY_IF_DIFFERENT)
        file(REMOVE "${File}.new")
        target_sources(${Target} PRIVATE "${File}")
        list(APPEND CheckedLists "${Target}|${File}")
        if("UI" IN_LIST Ordered)
            _engine_write_layout_presets(${Target} "${Ordered}")
        endif()
    endforeach()

    set(OrderFile "${CMAKE_BINARY_DIR}/Generated/ModuleOrder.cmake")
    string(APPEND OrderText "set(ModuleLists \"${CheckedLists}\")\n")
    file(WRITE "${OrderFile}.new" "${OrderText}")
    file(COPY_FILE "${OrderFile}.new" "${OrderFile}" ONLY_IF_DIFFERENT)
    file(REMOVE "${OrderFile}.new")
    _engine_add_test(Engine.ModuleOrder COMMAND "${CMAKE_COMMAND}" "-DOrder=${OrderFile}" -P "${ENGINE_CMAKE_DIR}/CheckModuleOrder.cmake")
    _engine_add_test(Engine.Initializers COMMAND "${CMAKE_COMMAND}" "-DEngine=${ENGINE_DIR}" -P "${ENGINE_CMAKE_DIR}/CheckInitializers.cmake")
endfunction()
cmake_language(DEFER DIRECTORY "${CMAKE_SOURCE_DIR}" CALL _engine_write_module_lists)

# Builds <Name>Tests from the module's Tests/ folder. Engine module tests are built only
# when ENGINE_BUILD_TESTS is on; project module tests are always built. The folder is looked
# for at every build, so a Tests/ folder made later is found without configuring again
function(_engine_add_module_tests Name TestDependencies)
    set(TestsDirectory "${CMAKE_CURRENT_SOURCE_DIR}/Tests")
    cmake_path(IS_PREFIX ENGINE_DIR "${CMAKE_CURRENT_SOURCE_DIR}" NORMALIZE IsEngineModule)
    if(IsEngineModule AND NOT ENGINE_BUILD_TESTS)
        return()
    endif()

    file(GLOB_RECURSE TestSources CONFIGURE_DEPENDS "${TestsDirectory}/*.cpp" "${TestsDirectory}/*.h")
    if(NOT TestSources)
        return()
    endif()

    # A module's tests also see its Private/ headers, so private libraries can be tested
    add_executable(${Name}Tests ${TestSources})
    target_include_directories(${Name}Tests PRIVATE "${TestsDirectory}" "${CMAKE_CURRENT_SOURCE_DIR}/Private")
    _engine_resolve_dependencies(TestTargets ${Name}Tests doctest_main ${TestDependencies})
    target_link_libraries(${Name}Tests PRIVATE EngineSettings ${Name} ${TestTargets})
    _engine_add_module_list(${Name}Tests)
    _engine_add_test(${Name}Tests COMMAND ${Name}Tests)
endfunction()

function(engine_module Name)
    cmake_parse_arguments(PARSE_ARGV 1 Arg "" "TYPE" "PUBLIC_DEPS;PRIVATE_DEPS;TEST_DEPS;LINUX_DEPS;WINDOWS_DEPS")
    if(Arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR
            "engine_module(${Name}): unexpected '${Arg_UNPARSED_ARGUMENTS}'. "
            "Expected TYPE, PUBLIC_DEPS, PRIVATE_DEPS, TEST_DEPS, LINUX_DEPS or WINDOWS_DEPS.")
    endif()
    if(DEFINED Arg_TYPE AND NOT Arg_TYPE STREQUAL "Editor")
        message(FATAL_ERROR "engine_module(${Name}): unknown TYPE '${Arg_TYPE}'. The only type is Editor.")
    endif()
    if(Name STREQUAL "Content")
        message(FATAL_ERROR "engine_module(Content): paths that start with Content mean the project's own files. Choose another name.")
    endif()

    file(GLOB_RECURSE Sources CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/Public/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/Private/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/Private/*.cpp")
    set(CppSources ${Sources})
    list(FILTER CppSources INCLUDE REGEX "\\.cpp$")
    if(NOT CppSources)
        message(FATAL_ERROR
            "engine_module(${Name}): no .cpp files found under ${CMAKE_CURRENT_SOURCE_DIR}/Private.")
    endif()

    # Developer tools are left out of Shipping builds: their files compile in every other configuration
    set(DeveloperSources ${Sources})
    list(FILTER DeveloperSources INCLUDE REGEX "/Private/Developer/")
    list(FILTER Sources EXCLUDE REGEX "/Private/Developer/")

    add_library(${Name} STATIC ${Sources})
    if(DeveloperSources)
        target_sources(${Name} PRIVATE "$<$<NOT:$<CONFIG:Shipping>>:${DeveloperSources}>")
    endif()
    target_include_directories(${Name}
        PUBLIC "${CMAKE_CURRENT_SOURCE_DIR}/Public"
        PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Private")

    _engine_resolve_dependencies(PublicTargets ${Name} ${Arg_PUBLIC_DEPS})
    _engine_resolve_dependencies(PrivateTargets ${Name} ${Arg_PRIVATE_DEPS})
    _engine_platform_dependencies(PlatformTargets ${Name} "${Arg_LINUX_DEPS}" "${Arg_WINDOWS_DEPS}")

    target_link_libraries(${Name}
        PUBLIC EngineSettings ${PublicTargets}
        PRIVATE ${PrivateTargets} ${PlatformTargets})

    # The module's startup code, when it has some, is its Private/M<Name>Module.cpp
    set_property(GLOBAL APPEND PROPERTY ENGINE_MODULES ${Name})
    set_property(GLOBAL PROPERTY ENGINE_SOURCE_DIR_${Name} "${CMAKE_CURRENT_SOURCE_DIR}")
    # Only editor modules, their tests, editors and command-line tools may depend on an editor module
    if(Arg_TYPE STREQUAL "Editor")
        set_property(GLOBAL APPEND PROPERTY ENGINE_EDITOR_MODULES ${Name})
        set_property(GLOBAL APPEND PROPERTY ENGINE_EDITOR_PROGRAMS ${Name}Tests)
    endif()
    _engine_reserve_name(${Name})
    set_property(GLOBAL PROPERTY ENGINE_MODULE_DEPENDENCIES_${Name} ${Arg_PUBLIC_DEPS} ${Arg_PRIVATE_DEPS})
    set(StartupFile "${CMAKE_CURRENT_SOURCE_DIR}/Private/M${Name}Module.cpp")
    if(EXISTS "${StartupFile}")
        set_source_files_properties("${StartupFile}" PROPERTIES COMPILE_DEFINITIONS "ENGINE_MODULE_NAME=${Name}")
        set_property(GLOBAL APPEND PROPERTY ENGINE_STARTUP_MODULES ${Name})
    endif()

    _engine_add_module_tests(${Name} "${Arg_TEST_DEPS}")
endfunction()

# Writes ThirdPartyNotices.txt into the build folder at configure time, from the license
# texts in ThirdParty/Licenses and the UI module's font and icon licenses. A changed license
# text configures again
function(_engine_third_party_notices OutVariable)
    set(Notices "${CMAKE_BINARY_DIR}/ThirdPartyNotices.txt")
    file(GLOB LicenseFiles CONFIGURE_DEPENDS
        "${ENGINE_DIR}/ThirdParty/Licenses/*.txt"
        "${ENGINE_DIR}/Source/Engine/UI/Resources/Fonts/*-OFL.txt"
        "${ENGINE_DIR}/Source/Engine/UI/Resources/Fonts/*-LICENSE.txt")
    list(SORT LicenseFiles)
    set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS ${LicenseFiles})
    set(Text "Third-party notices\n\nThis program contains code, fonts and icons from the projects below. Their licenses ask that these notices go with every copy.\n")
    foreach(File IN LISTS LicenseFiles)
        get_filename_component(Name "${File}" NAME_WE)
        file(READ "${File}" Content)
        string(APPEND Text "\n\n==================== ${Name} ====================\n\n${Content}")
    endforeach()
    file(WRITE "${Notices}.new" "${Text}")
    file(COPY_FILE "${Notices}.new" "${Notices}" ONLY_IF_DIFFERENT)
    file(REMOVE "${Notices}.new")
    set(${OutVariable} "${Notices}" PARENT_SCOPE)
endfunction()

# Puts ThirdPartyNotices.txt next to Target's executable. Every program shares one output
# folder, so one ThirdPartyNotices target copies the file there once, and each program
# waits for it; programs linked side by side never copy over each other
function(_engine_ship_notices Target)
    if(NOT TARGET ThirdPartyNotices)
        _engine_third_party_notices(Notices)
        set(Shipped "${CMAKE_RUNTIME_OUTPUT_DIRECTORY}/ThirdPartyNotices.txt")
        add_custom_command(OUTPUT "${Shipped}"
            COMMAND ${CMAKE_COMMAND} -E copy "${Notices}" "${Shipped}"
            DEPENDS "${Notices}"
            VERBATIM)
        add_custom_target(ThirdPartyNotices DEPENDS "${Shipped}")
    endif()
    add_dependencies(${Target} ThirdPartyNotices)
endfunction()

function(engine_program Name)
    cmake_parse_arguments(PARSE_ARGV 1 Arg "" "" "DEPS;LINUX_DEPS;WINDOWS_DEPS;SMOKE_TEST_ARGUMENTS")
    if(Arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR
            "engine_program(${Name}): unexpected '${Arg_UNPARSED_ARGUMENTS}'. "
            "Expected DEPS, LINUX_DEPS, WINDOWS_DEPS or SMOKE_TEST_ARGUMENTS.")
    endif()

    file(GLOB_RECURSE Sources CONFIGURE_DEPENDS
        "${CMAKE_CURRENT_SOURCE_DIR}/Private/*.h"
        "${CMAKE_CURRENT_SOURCE_DIR}/Private/*.cpp")
    if(NOT Sources)
        message(FATAL_ERROR "engine_program(${Name}): no files found under ${CMAKE_CURRENT_SOURCE_DIR}/Private.")
    endif()

    add_executable(${Name} ${Sources})
    target_include_directories(${Name} PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Private")
    set_property(GLOBAL PROPERTY ENGINE_SOURCE_DIR_${Name} "${CMAKE_CURRENT_SOURCE_DIR}")
    _engine_reserve_name(${Name})

    _engine_resolve_dependencies(Targets ${Name} ${Arg_DEPS})
    _engine_platform_dependencies(PlatformTargets ${Name} "${Arg_LINUX_DEPS}" "${Arg_WINDOWS_DEPS}")
    target_link_libraries(${Name} PRIVATE EngineSettings ${Targets} ${PlatformTargets})
    _engine_add_module_list(${Name})
    _engine_ship_notices(${Name})

    if(Arg_SMOKE_TEST_ARGUMENTS)
        _engine_add_test(${Name}.Smoke COMMAND ${Name} ${Arg_SMOKE_TEST_ARGUMENTS} ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
    endif()
endfunction()

function(engine_project Name)
    cmake_parse_arguments(PARSE_ARGV 1 Arg "" "" "ENGINE")
    if(Arg_UNPARSED_ARGUMENTS)
        message(FATAL_ERROR
            "engine_project(${Name}): unexpected '${Arg_UNPARSED_ARGUMENTS}'. Expected ENGINE.")
    endif()

    # Every folder of Source/ that holds a CMakeLists.txt is a gameplay module of the project
    get_property(EngineModules GLOBAL PROPERTY ENGINE_MODULES)
    list(LENGTH EngineModules EngineModuleCount)
    file(GLOB ModuleFiles CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Source/*/CMakeLists.txt")
    foreach(ModuleFile IN LISTS ModuleFiles)
        cmake_path(GET ModuleFile PARENT_PATH ModuleDirectory)
        add_subdirectory("${ModuleDirectory}")
    endforeach()
    get_property(AllModules GLOBAL PROPERTY ENGINE_MODULES)
    list(SUBLIST AllModules ${EngineModuleCount} -1 ProjectModules)
    list(SUBLIST AllModules 0 ${EngineModuleCount} EngineModules)
    if(NOT ProjectModules)
        message(FATAL_ERROR "engine_project(${Name}): no module found. Add a folder Source/<Module> with a CMakeLists.txt that calls engine_module.")
    endif()

    # The game links the project's runtime modules; its editor and command-line tool link them all,
    # with every engine editor module but the editor's own shell
    get_property(EditorModules GLOBAL PROPERTY ENGINE_EDITOR_MODULES)
    set(GameModules ${ProjectModules})
    if(EditorModules)
        list(REMOVE_ITEM GameModules ${EditorModules})
    endif()
    set(LinkedEditorModules "")
    foreach(Module IN LISTS EngineModules)
        if(Module IN_LIST EditorModules AND NOT Module STREQUAL "EditorShell")
            list(APPEND LinkedEditorModules ${Module})
        endif()
    endforeach()
    set_property(GLOBAL APPEND PROPERTY ENGINE_EDITOR_PROGRAMS ${Name}Editor ${Name}CLI)
    if(NOT GameModules)
        message(FATAL_ERROR "engine_project(${Name}): no runtime module found. A game needs a module that is not TYPE Editor.")
    endif()

    set(ENGINE_PROJECT_NAME "${Name}")
    set(MainFile "${CMAKE_CURRENT_BINARY_DIR}/Generated/${Name}GameMain.cpp")
    configure_file("${ENGINE_CMAKE_DIR}/Templates/GameMain.cpp.in" "${MainFile}" @ONLY)

    # The target is <Name>Game because <Name> is usually the gameplay module; the
    # executable file itself is named after the project
    add_executable(${Name}Game "${MainFile}")
    set_target_properties(${Name}Game PROPERTIES OUTPUT_NAME "${Name}")
    _engine_resolve_dependencies(GameTargets ${Name}Game GameProgram ${GameModules} ${Arg_ENGINE})
    target_link_libraries(${Name}Game PRIVATE EngineSettings ${GameTargets})
    _engine_add_module_list(${Name}Game)
    _engine_ship_notices(${Name}Game)

    # Smoke test: start the game with an invisible window and quit after a few frames
    _engine_add_test(${Name}Game.Smoke COMMAND ${Name}Game -ExitAfterFrames=10 ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

    # Modules test: the game starts each of the project's modules that has startup code, though
    # nothing but its folder names it. The log lists the started modules in dependency order
    set_property(GLOBAL PROPERTY ENGINE_MODULE_ORDER "")
    set_property(GLOBAL PROPERTY ENGINE_MODULE_VISITED "")
    foreach(Module IN LISTS GameModules)
        _engine_order_module(${Module})
    endforeach()
    get_property(OrderedModules GLOBAL PROPERTY ENGINE_MODULE_ORDER)
    get_property(StartupModules GLOBAL PROPERTY ENGINE_STARTUP_MODULES)
    set(ModulesPattern "")
    foreach(Module IN LISTS OrderedModules)
        if(Module IN_LIST GameModules AND Module IN_LIST StartupModules)
            string(APPEND ModulesPattern "[ ,]${Module}[,.]")
        endif()
    endforeach()
    if(ModulesPattern)
        string(REPLACE "][ ,]" "].*[ ,]" ModulesPattern "${ModulesPattern}")
        _engine_add_test(${Name}Game.Modules COMMAND ${Name}Game -ExitAfterFrames=1 ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
        set_tests_properties(${Name}Game.Modules PROPERTIES PASS_REGULAR_EXPRESSION "Registered the modules:.*${ModulesPattern}")
    endif()

    # Benchmark smoke test: a short benchmark that writes its report into the build folder
    _engine_add_test(${Name}Game.Benchmark COMMAND ${Name}Game -Benchmark=1 -assets.ReadCooked=false "-BenchmarkReport=${CMAKE_CURRENT_BINARY_DIR}/Benchmark.toml" ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

    # Golden-image tests: each Tests/Golden/<Test>.toml draws a scene offscreen and compares the
    # frame with <Test>.png beside it; the frame and the difference go into the build folder
    file(GLOB GoldenTests CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Tests/Golden/*.toml")
    foreach(GoldenTest IN LISTS GoldenTests)
        get_filename_component(GoldenName "${GoldenTest}" NAME_WE)

        # A test that runs console commands, or whose scene does, needs the console, and one with
        # the game's own options may use test options; Shipping builds leave both out. Editing a
        # test's file reconfigures, so the choice follows its keys
        set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${GoldenTest}")
        file(READ "${GoldenTest}" GoldenText)
        if(CMAKE_BUILD_TYPE STREQUAL "Shipping"
            AND GoldenText MATCHES "(^|\n)(Exec[ \t]*=|Arguments[ \t]*=|NeedsConsole[ \t]*=[ \t]*true)")
            continue()
        endif()
        _engine_add_test(${Name}Game.Golden.${GoldenName} COMMAND ${Name}Game "-Golden=${GoldenTest}" "-GoldenOutput=${CMAKE_CURRENT_BINARY_DIR}/Golden" ENVIRONMENT "SDL_VIDEO_DRIVER=offscreen")
    endforeach()

    # The editor: the same gameplay modules with the editor program, as <Name>Editor. A
    # Shipping build is for players, so it has no editor
    get_property(MultiConfig GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
    if(MultiConfig OR NOT CMAKE_BUILD_TYPE STREQUAL "Shipping")
        set(EditorMainFile "${CMAKE_CURRENT_BINARY_DIR}/Generated/${Name}EditorMain.cpp")
        configure_file("${ENGINE_CMAKE_DIR}/Templates/EditorShellMain.cpp.in" "${EditorMainFile}" @ONLY)
        add_executable(${Name}Editor "${EditorMainFile}")
        _engine_resolve_dependencies(EditorTargets ${Name}Editor EditorShell ${ProjectModules} ${LinkedEditorModules} ${Arg_ENGINE})
        target_link_libraries(${Name}Editor PRIVATE EngineSettings ${EditorTargets})
        _engine_add_module_list(${Name}Editor)

        # The editor and the command-line tool link more modules than the game: they show only the
        # content that the game finds too
        set_target_properties(${Name}Editor PROPERTIES ENGINE_CONTENT_TARGET ${Name}Game)
        _engine_ship_notices(${Name}Editor)
        _engine_add_test(${Name}Editor.Smoke COMMAND ${Name}Editor -ExitAfterFrames=10 ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")

        # Command-file tests: each Tests/Editor/<Test>.commands drives the editor hidden, line by
        # line; its pictures and report go into the build folder, and the report must equal
        # Tests/Editor/Baselines/<Test>.json when that file exists
        file(GLOB EditorScripts CONFIGURE_DEPENDS "${CMAKE_CURRENT_SOURCE_DIR}/Tests/Editor/*.commands")
        foreach(EditorScript IN LISTS EditorScripts)
            get_filename_component(ScriptName "${EditorScript}" NAME_WE)
            _engine_add_test(${Name}Editor.Script.${ScriptName}
                COMMAND "${CMAKE_COMMAND}" "-DEditor=$<TARGET_FILE:${Name}Editor>" "-DCommands=${EditorScript}"
                    "-DOutput=${CMAKE_CURRENT_BINARY_DIR}/EditorScripts/${ScriptName}"
                    "-DBaseline=${CMAKE_CURRENT_SOURCE_DIR}/Tests/Editor/Baselines/${ScriptName}.json" -P "${ENGINE_CMAKE_DIR}/RunEditorScript.cmake"
                ENVIRONMENT "SDL_VIDEO_DRIVER=offscreen")
            # They draw with the GPU even when hidden, so a machine without one skips them with ctest -LE Gpu
            set_tests_properties(${Name}Editor.Script.${ScriptName} PROPERTIES TIMEOUT 120 LABELS Gpu)
        endforeach()

        # The command-line tool: the editor's commands without a window, as <Name>CLI
        set(CliMainFile "${CMAKE_CURRENT_BINARY_DIR}/Generated/${Name}CliMain.cpp")
        configure_file("${ENGINE_CMAKE_DIR}/Templates/CliMain.cpp.in" "${CliMainFile}" @ONLY)
        add_executable(${Name}CLI "${CliMainFile}")
        _engine_resolve_dependencies(CliTargets ${Name}CLI CliProgram ${ProjectModules} ${LinkedEditorModules} ${Arg_ENGINE})
        target_link_libraries(${Name}CLI PRIVATE EngineSettings ${CliTargets})
        _engine_add_module_list(${Name}CLI)
        set_target_properties(${Name}CLI PROPERTIES ENGINE_CONTENT_TARGET ${Name}Game)
        _engine_ship_notices(${Name}CLI)
        _engine_add_test(${Name}CLI.Smoke COMMAND ${Name}CLI help entity.list)
    endif()
endfunction()

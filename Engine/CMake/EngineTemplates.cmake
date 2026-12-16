# Compiles the code of new projects with the engine's own tests: the code that all templates share, and that
# of each template with its own. The module is named <Folder>Template, such as SharedTemplate, so a change
# of the engine that breaks new projects breaks this build

function(engine_compile_templates)
    file(GLOB SourceDirectories CONFIGURE_DEPENDS "${ENGINE_DIR}/Templates/*/Source")
    foreach(SourceDirectory IN LISTS SourceDirectories)
        cmake_path(GET SourceDirectory PARENT_PATH TemplateDirectory)
        cmake_path(GET TemplateDirectory FILENAME TemplateName)
        set(ProjectName "${TemplateName}Template")
        set(ProjectDirectory "${CMAKE_BINARY_DIR}/Templates/${ProjectName}")

        # A project has these files with its name filled in, in the paths and in the text
        file(GLOB_RECURSE SourceFiles RELATIVE "${TemplateDirectory}" CONFIGURE_DEPENDS "${TemplateDirectory}/Source/*")
        foreach(SourceFile IN LISTS SourceFiles)
            set_property(DIRECTORY APPEND PROPERTY CMAKE_CONFIGURE_DEPENDS "${TemplateDirectory}/${SourceFile}")
            file(READ "${TemplateDirectory}/${SourceFile}" Text)
            string(REPLACE "{{ProjectName}}" "${ProjectName}" Text "${Text}")
            string(REPLACE "__ProjectName__" "${ProjectName}" ProjectFile "${SourceFile}")
            file(CONFIGURE OUTPUT "${ProjectDirectory}/${ProjectFile}" CONTENT "${Text}" @ONLY)
        endforeach()

        file(GLOB ModuleFiles "${ProjectDirectory}/Source/*/CMakeLists.txt")
        foreach(ModuleFile IN LISTS ModuleFiles)
            cmake_path(GET ModuleFile PARENT_PATH ModuleDirectory)
            add_subdirectory("${ModuleDirectory}" "${ModuleDirectory}/Build")
        endforeach()
    endforeach()
endfunction()

# Runs each project template: the Launcher makes a project from it, and TemplateGame, the game that the
# shared code makes, plays the startup scene of that project for a second without a window
function(engine_test_templates)
    set(ENGINE_PROJECT_NAME "SharedTemplate")
    set(MainFile "${CMAKE_BINARY_DIR}/Generated/TemplateGameMain.cpp")
    configure_file("${ENGINE_CMAKE_DIR}/Templates/GameMain.cpp.in" "${MainFile}" @ONLY)
    add_executable(TemplateGame "${MainFile}")
    _engine_resolve_dependencies(GameTargets TemplateGame GameProgram SharedTemplate)
    target_link_libraries(TemplateGame PRIVATE EngineSettings ${GameTargets})
    _engine_add_module_list(TemplateGame)
    _engine_ship_notices(TemplateGame)

    file(GLOB TemplateFiles CONFIGURE_DEPENDS "${ENGINE_DIR}/Templates/*/Template.toml")
    foreach(TemplateFile IN LISTS TemplateFiles)
        cmake_path(GET TemplateFile PARENT_PATH TemplateDirectory)
        cmake_path(GET TemplateDirectory FILENAME TemplateName)
        _engine_add_test(Templates.${TemplateName}
            COMMAND "${CMAKE_COMMAND}" "-DLauncher=$<TARGET_FILE:Launcher>" "-DGame=$<TARGET_FILE:TemplateGame>"
                "-DTemplate=${TemplateFile}" "-DOutput=${CMAKE_BINARY_DIR}/TemplateProjects" -P "${ENGINE_CMAKE_DIR}/RunTemplate.cmake"
            ENVIRONMENT "SDL_VIDEO_DRIVER=dummy")
    endforeach()
endfunction()

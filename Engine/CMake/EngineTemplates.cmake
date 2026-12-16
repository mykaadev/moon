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

# Compiles the code of each project template with the engine's own tests, as the module of a project named
# <Template>Template, so a change of the engine that breaks new projects breaks this build

function(engine_compile_templates)
    file(GLOB TemplateFiles CONFIGURE_DEPENDS "${ENGINE_DIR}/Templates/*/Template.toml")
    foreach(TemplateFile IN LISTS TemplateFiles)
        cmake_path(GET TemplateFile PARENT_PATH TemplateDirectory)
        cmake_path(GET TemplateDirectory FILENAME TemplateName)
        set(ProjectName "${TemplateName}Template")
        set(ProjectDirectory "${CMAKE_BINARY_DIR}/Templates/${ProjectName}")

        # A project is the template's files with its name filled in, in the paths and in the text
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

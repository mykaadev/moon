# Makes a project from a template with the Launcher, and runs it for a second. Fails when a step fails,
# or when the game reports a warning or an error: a new project starts without one
#
#   cmake -DLauncher=<program> -DGame=<program> -DTemplate=<Template.toml> -DOutput=<folder> -P RunTemplate.cmake

cmake_path(GET Template PARENT_PATH TemplateDirectory)
cmake_path(GET TemplateDirectory FILENAME ProjectName)
file(STRINGS "${Template}" NameLine REGEX "^Name = ")
string(REGEX REPLACE "^Name = \"(.*)\"$" "\\1" TemplateName "${NameLine}")

file(REMOVE_RECURSE "${Output}/${ProjectName}")
file(MAKE_DIRECTORY "${Output}")
execute_process(COMMAND "${Launcher}" "-NewProject=${ProjectName}" "-Location=${Output}" "-Template=${TemplateName}"
    RESULT_VARIABLE Result OUTPUT_VARIABLE Text ERROR_VARIABLE Text)
if(NOT Result EQUAL 0)
    message(FATAL_ERROR "The Launcher cannot make a project from '${TemplateName}':\n${Text}")
endif()

execute_process(COMMAND "${Game}" "-Project=${Output}/${ProjectName}/${ProjectName}.project" -ExitAfterFrames=60
    RESULT_VARIABLE Result OUTPUT_VARIABLE Text ERROR_VARIABLE Text)
message("${Text}")
if(NOT Result EQUAL 0 OR Text MATCHES "(Warning|Error): ")
    message(FATAL_ERROR "A project made from '${TemplateName}' does not start cleanly.")
endif()
# Runs the editor hidden on a command file and fails, printing its report, unless every line
# succeeded. The pictures and Report.json go in Output, which starts empty
#
#   cmake -DEditor=<SandboxEditor> -DCommands=<EditScene.commands> -DOutput=<folder> -P RunEditorScript.cmake

file(REMOVE_RECURSE "${Output}")
file(MAKE_DIRECTORY "${Output}")
execute_process(
    COMMAND "${Editor}" "-RunFile=${Commands}" "-RunReport=${Output}/Report.json"
    WORKING_DIRECTORY "${Output}"
    RESULT_VARIABLE ExitCode)
if(NOT ExitCode EQUAL 0)
    set(Report "(no report)")
    if(EXISTS "${Output}/Report.json")
        file(READ "${Output}/Report.json" Report)
    endif()
    message(FATAL_ERROR "RunEditorScript: the editor exited with ${ExitCode}\n${Report}")
endif()

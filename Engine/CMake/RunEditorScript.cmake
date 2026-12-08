# Runs the editor hidden on a command file and fails unless every line succeeded and every
# picture it saved is there. The pictures and Report.json go in Output, which starts empty
#
#   cmake -DEditor=<SandboxEditor> -DCommands=<EditScene.commands> -DOutput=<folder> -P RunEditorScript.cmake

file(REMOVE_RECURSE "${Output}")
file(MAKE_DIRECTORY "${Output}")
execute_process(
    COMMAND "${Editor}" "-RunFile=${Commands}" "-RunReport=${Output}/Report.json"
    WORKING_DIRECTORY "${Output}"
    RESULT_VARIABLE ExitCode)
if(NOT EXISTS "${Output}/Report.json")
    message(FATAL_ERROR "RunEditorScript: the editor exited with ${ExitCode} and wrote no report")
endif()

# The report says what each line did; the error, or else the first failed line, is the reason given
file(READ "${Output}/Report.json" Report)
string(JSON Succeeded GET "${Report}" ok)
string(JSON LineCount LENGTH "${Report}" lines)
if(NOT Succeeded OR NOT ExitCode EQUAL 0)
    string(JSON ErrorType TYPE "${Report}" error)
    set(Reason "")
    if(ErrorType STREQUAL "STRING")
        string(JSON Reason GET "${Report}" error)
    elseif(LineCount GREATER 0)
        math(EXPR LastLine "${LineCount} - 1")
        foreach(Index RANGE ${LastLine})
            string(JSON LineSucceeded GET "${Report}" lines ${Index} ok)
            if(NOT LineSucceeded)
                string(JSON Line GET "${Report}" lines ${Index} line)
                string(JSON Message GET "${Report}" lines ${Index} message)
                set(Reason "'${Line}': ${Message}")
                break()
            endif()
        endforeach()
    endif()
    message(FATAL_ERROR "RunEditorScript: exit code ${ExitCode}. ${Reason}")
endif()

string(JSON PictureCount LENGTH "${Report}" pictures)
if(PictureCount GREATER 0)
    math(EXPR LastPicture "${PictureCount} - 1")
    foreach(Index RANGE ${LastPicture})
        string(JSON Picture GET "${Report}" pictures ${Index})
        if(NOT EXISTS "${Output}/${Picture}" AND NOT EXISTS "${Picture}")
            message(FATAL_ERROR "RunEditorScript: the picture ${Picture} is missing")
        endif()
    endforeach()
endif()
message(STATUS "RunEditorScript: ${LineCount} lines succeeded, ${PictureCount} pictures saved")

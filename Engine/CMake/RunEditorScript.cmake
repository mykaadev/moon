# Runs the editor hidden on a command file and fails, printing its report, unless every line
# succeeded. When Baseline is given, the report without its "file" path is also saved as
# Output/Baseline.json, ready to copy over the baseline, and must equal the baseline when that file
# exists. The pictures and the reports go in Output, which starts empty
#
#   cmake -DEditor=<SandboxEditor> -DCommands=<EditScene.commands> -DOutput=<folder>
#         [-DBaseline=<EditScene.json>] -P RunEditorScript.cmake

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

if(NOT Baseline)
    return()
endif()
file(READ "${Output}/Report.json" Report)
string(JSON Report REMOVE "${Report}" file)
file(WRITE "${Output}/Baseline.json" "${Report}\n")
if(NOT EXISTS "${Baseline}")
    return()
endif()

file(READ "${Baseline}" Expected)
string(JSON Expected ERROR_VARIABLE Ignored REMOVE "${Expected}" file)
string(JSON Same EQUAL "${Report}" "${Expected}")
if(Same)
    return()
endif()

# Names the first line whose result differs, or the first other key that does
set(Difference "the reports differ outside their lines")
string(JSON ReportLines ERROR_VARIABLE Ignored GET "${Report}" lines)
string(JSON ExpectedLines ERROR_VARIABLE Ignored GET "${Expected}" lines)
string(JSON ReportCount ERROR_VARIABLE Ignored LENGTH "${Report}" lines)
string(JSON ExpectedCount ERROR_VARIABLE Ignored LENGTH "${Expected}" lines)
if(ReportCount MATCHES "^[0-9]+$" AND ExpectedCount MATCHES "^[0-9]+$")
    set(Count ${ReportCount})
    if(ExpectedCount LESS Count)
        set(Count ${ExpectedCount})
    endif()
    set(Index 0)
    while(Index LESS Count)
        string(JSON ReportLine GET "${ReportLines}" ${Index})
        string(JSON ExpectedLine GET "${ExpectedLines}" ${Index})
        string(JSON SameLine EQUAL "${ReportLine}" "${ExpectedLine}")
        if(NOT SameLine)
            math(EXPR Number "${Index} + 1")
            set(Difference "line ${Number} differs\nexpected: ${ExpectedLine}\ngot:      ${ReportLine}")
            break()
        endif()
        math(EXPR Index "${Index} + 1")
    endwhile()
    if(Index EQUAL Count AND NOT ReportCount EQUAL ExpectedCount)
        set(Difference "the report has ${ReportCount} lines, the baseline ${ExpectedCount}")
    endif()
endif()
message(FATAL_ERROR "RunEditorScript: the report differs from ${Baseline}: ${Difference}\n"
    "To accept the new report, copy ${Output}/Baseline.json over the baseline")

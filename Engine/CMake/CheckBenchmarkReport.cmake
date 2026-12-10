# Runs a game's benchmark on one scene and fails unless the median of Key in the report's
# [Traced] table, a GPU zone or a counter, is at least Minimum
#
#   cmake -DGame=<SandboxGame> -DScene=CullingAndLod/OcclusionWall -DKey=Render.Occluded -DMinimum=1000 -DOutput=<folder> -P CheckBenchmarkReport.cmake

file(REMOVE_RECURSE "${Output}")
file(MAKE_DIRECTORY "${Output}")
set(Report "${Output}/Benchmark.toml")
execute_process(
    COMMAND "${Game}" "-Open=${Scene}" -Benchmark=1 -Offscreen "-BenchmarkReport=${Report}"
    RESULT_VARIABLE ExitCode
    OUTPUT_QUIET ERROR_QUIET)
if(NOT ExitCode EQUAL 0 OR NOT EXISTS "${Report}")
    message(FATAL_ERROR "CheckBenchmarkReport: the benchmark of ${Scene} exited with ${ExitCode} and no report")
endif()
file(STRINGS "${Report}" Line REGEX "^\"${Key}\" = ")
if(NOT Line)
    message(FATAL_ERROR "CheckBenchmarkReport: the report of ${Scene} has no ${Key}")
endif()
string(REGEX REPLACE "^\"${Key}\" = ([0-9.]+).*$" "\\1" Value "${Line}")
if(Value LESS Minimum)
    message(FATAL_ERROR "CheckBenchmarkReport: ${Key} in ${Scene} is ${Value}, below ${Minimum}")
endif()
message(STATUS "CheckBenchmarkReport: ${Key} in ${Scene} is ${Value}")

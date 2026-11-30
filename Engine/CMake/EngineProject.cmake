# Included by a game project's CMakeLists.txt, right after its project() call. Brings in
# the engine build settings, the module functions and the engine itself. Only the engine
# targets the game actually uses get built

include_guard(GLOBAL)

include("${CMAKE_CURRENT_LIST_DIR}/EngineSettings.cmake")
include("${CMAKE_CURRENT_LIST_DIR}/EngineModule.cmake")

enable_testing()

add_subdirectory("${ENGINE_DIR}" "${CMAKE_BINARY_DIR}/Engine" EXCLUDE_FROM_ALL)

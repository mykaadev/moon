# Built with the engine on its own. The profiler's viewer reads what Debug and Development
# builds record; Shipping builds record nothing
get_property(EngineMultiConfig GLOBAL PROPERTY GENERATOR_IS_MULTI_CONFIG)
if(NOT PROJECT_IS_TOP_LEVEL OR (NOT EngineMultiConfig AND CMAKE_BUILD_TYPE STREQUAL "Shipping"))
    return()
endif()

engine_program(Insights
    DEPS                  Application
    SMOKE_TEST_ARGUMENTS  -ExitAfterFrames=10
)

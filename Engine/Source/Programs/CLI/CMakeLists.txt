engine_module(CliProgram
    PUBLIC_DEPS  GameProgram
    PRIVATE_DEPS Projects Authoring
    TEST_DEPS    Authoring
)

if(TARGET CliProgramTests)
    target_include_directories(CliProgramTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Private")
endif()

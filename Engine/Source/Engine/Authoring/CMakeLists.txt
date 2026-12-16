engine_module(Authoring
    PUBLIC_DEPS   Assets World
    PRIVATE_DEPS  Physics3D bc7enc meshoptimizer
    TEST_DEPS     meshoptimizer
)

if(TARGET AuthoringTests)
    target_include_directories(AuthoringTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Private")

    # The tests check the content that the engine's own modules ship
    target_compile_definitions(AuthoringTests PRIVATE ENGINE_DIRECTORY="${ENGINE_DIR}")
endif()

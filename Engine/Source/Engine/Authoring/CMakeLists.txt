engine_module(Authoring
    PUBLIC_DEPS   Assets World
    PRIVATE_DEPS  Physics3D bc7enc meshoptimizer
    TEST_DEPS     meshoptimizer
)

if(TARGET AuthoringTests)
    target_include_directories(AuthoringTests PRIVATE "${CMAKE_CURRENT_SOURCE_DIR}/Private")
endif()

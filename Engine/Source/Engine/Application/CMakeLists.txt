# The feature modules (physics, terrain, game UI) are named by the programs and games that use
# them. The physics shapes a frame draws still come from both physics modules
engine_module(Application
    PUBLIC_DEPS   Core Assets World UI Platform Input Audio Rendering
    PRIVATE_DEPS  Physics2D Physics3D
)

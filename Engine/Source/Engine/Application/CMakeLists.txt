# The feature modules (physics, terrain, game UI) are named by the programs and games that use
# them. Both physics modules stay linked, so every program registers them in the same order
engine_module(Application
    PUBLIC_DEPS   Core Assets World UI Platform Input Audio Rendering
    PRIVATE_DEPS  Physics2D Physics3D
)

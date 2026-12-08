# Vehicles team: assets

Sizes are X by Y by Z in meters, in Blender axes: X is right, -Y is the front, Z is up. Every image is a 1024 by 1024 PNG inside the .glb, baked in threes: base color (`_BaseColor`), roughness in green and metalness in blue (`_MetalRough`), and a tangent-space normal image (`_Normal`) of the foil's crinkles, the mesh weave, the radiator's cell lines. Chipped edges show bare metal where the paint wears off to metal; dust is rough and dull. Parts that share a material are joined, so each material is one section. Each asset also has simpler `_LOD1` and `_LOD2` nodes: its finished parts reduced to a half and a quarter of their triangles, piece by piece, on the same images. Collision is `COL_Box_` and `COL_Hull_` nodes, never drawn.

- **Crate**: 1,892 triangles. 1.08 x 1.01 x 1.01 m. Materials: M_CratePanel, M_AluminumFrame, M_SafetyOrange, M_DarkRubber. Images: T_Crate_BaseColor, T_Crate_MetalRough, T_Crate_Normal. Levels: 904 and 462 triangles. Collision: one box.
- **FuelTank**: 1,856 triangles. 2.12 x 1.00 x 1.46 m. Materials: M_TankPaint, M_SkidSteel, M_SafetyOrange, M_Stainless, M_Brass, M_Rubber. Images: T_FuelTank_BaseColor, T_FuelTank_MetalRough, T_FuelTank_Normal. Levels: 928 and 462 triangles. Collision: one box.
- **Rover** (without wheels): 9,852 triangles, or 17,244 with its six wheels. 2.98 x 4.49 x 2.60 m without wheels (the body starts 0.27 m above the ground). With wheels it is 2.98 x 4.49 x 2.88 m, standing on the ground. Materials: M_PaintWhite, M_PaintGray, M_Radiator, M_SafetyOrange, M_DarkComposite, M_BareAluminum, M_SeatWebbing, M_FoilGold, M_ScreenGlow (glows), M_LampWarm (glows), M_LampRed (glows), M_Lens. Three sets of images: T_Rover_Body, T_Rover_Frame, T_Rover_Detail, each with its `_BaseColor`, `_MetalRough` and `_Normal`. Levels: 4,915 and 2,462 triangles without wheels. Collision: `COL_Box_Chassis`, 2.3 x 4.4 x 0.6 m centered 0.9 m up, the box the game drives on.
- **RoverWheel**: 1,232 triangles. 0.29 x 0.82 x 0.83 m (radius 0.41 m to the tread tips). Origin at the wheel's center, axle along X, hub cap facing +X. Materials: M_WheelMesh, M_WheelChevron, M_WheelHub, M_WheelCap. Images: T_RoverWheel_BaseColor, T_RoverWheel_MetalRough, T_RoverWheel_Normal. Levels: 582 and 307 triangles.
- **Lander**: 9,516 triangles. 5.98 x 5.98 x 5.92 m. Materials: M_PaintWhite, M_PaintGray, M_Radiator, M_FoilGold, M_FoilSilver, M_DarkComposite, M_BareMetal, M_SafetyOrange, M_EngineNiobium, M_WindowWarm (glows), M_LampWarm (glows), M_NavRed (glows), M_NavGreen (glows). Three sets of images: T_Lander_Cabin, T_Lander_Descent, T_Lander_Detail, each with its `_BaseColor`, `_MetalRough` and `_Normal`. Levels: 4,702 and 2,377 triangles. Collision: hulls of the descent stage with its bell, the cabin with its tunnel, and each leg with its footpad.

## Rover wheel positions

Wheel centers in the rover's space, meters, Blender axes:

Left and right are the rover's own, facing its front (-Y), so its left side is +X.

| Wheel | X | Y | Z | Turn about Z |
| --- | --- | --- | --- | --- |
| Front left | +1.31 | -1.45 | 0.40 | 0° |
| Front right | -1.31 | -1.45 | 0.40 | 180° |
| Middle left | +1.31 | 0.00 | 0.40 | 0° |
| Middle right | -1.31 | 0.00 | 0.40 | 180° |
| Rear left | +1.31 | +1.45 | 0.40 | 0° |
| Rear right | -1.31 | +1.45 | 0.40 | 180° |

- Spin each wheel about its own X axis. A wheel turned 180° spins the other way for the same travel.
- The rolling radius is 0.40 m. The chevron treads reach 0.416 m, so they sink 1.6 cm into the regolith.
- The hub motors, swing arms, shocks and fenders are part of Rover.glb and stay still.
- The turn keeps every hub cap facing outward.
- In the engine's axes (+X forward, +Y right, +Z up, centimeters, as its glTF reader converts them) the front left wheel is at (145, -131, 40) and the front right wheel at (145, 131, 40).

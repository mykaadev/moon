# Vehicle assets

Sizes are X × Y × Z in meters, in Blender axes: X is right, the front is toward -Y, and Z is up.

## Catalog

| Asset | Size | Triangles | `_LOD1` | `_LOD2` |
| --- | --- | --- | --- | --- |
| Crate | 1.08 × 1.01 × 1.01 | 1,892 | 904 | 462 |
| FuelTank | 2.12 × 1.00 × 1.46 | 1,856 | 928 | 462 |
| Rover, without wheels | 2.98 × 4.49 × 2.60 | 9,852 | 4,915 | 2,462 |
| RoverWheel | 0.29 × 0.82 × 0.83 | 1,232 | 582 | 307 |
| Lander | 5.98 × 5.98 × 5.92 | 9,516 | 4,702 | 2,377 |

The rover with its six wheels has 17,244 triangles and is 2.98 × 4.49 × 2.88 m. Without wheels, its body starts 0.27 m above the ground.

## Collision

| Asset | Shapes |
| --- | --- |
| Crate | One box |
| FuelTank | One box |
| Rover | `COL_Box_Chassis`: 2.3 × 4.4 × 0.6 m, with its center 0.9 m above the ground |
| RoverWheel | The rover prefab gives each wheel a collider |
| Lander | Hulls for the descent stage with its bell, the cabin with its tunnel, and each leg with its footpad |

## Materials

Materials with the note "glows" give off light.

| Asset | Materials |
| --- | --- |
| Crate | `M_CratePanel`, `M_AluminumFrame`, `M_SafetyOrange`, `M_DarkRubber` |
| FuelTank | `M_TankPaint`, `M_SkidSteel`, `M_SafetyOrange`, `M_Stainless`, `M_Brass`, `M_Rubber` |
| Rover | `M_PaintWhite`, `M_PaintGray`, `M_Radiator`, `M_SafetyOrange`, `M_DarkComposite`, `M_BareAluminum`, `M_SeatWebbing`, `M_FoilGold`, `M_ScreenGlow` (glows), `M_LampWarm` (glows), `M_LampRed` (glows), `M_Lens` |
| RoverWheel | `M_WheelMesh`, `M_WheelChevron`, `M_WheelHub`, `M_WheelCap` |
| Lander | `M_PaintWhite`, `M_PaintGray`, `M_Radiator`, `M_FoilGold`, `M_FoilSilver`, `M_DarkComposite`, `M_BareMetal`, `M_SafetyOrange`, `M_EngineNiobium`, `M_WindowWarm` (glows), `M_LampWarm` (glows), `M_NavRed` (glows), `M_NavGreen` (glows) |

## Images

Each image is a 1024 × 1024 PNG in the `.glb` file. Each set has 3 images.

| Image | Content |
| --- | --- |
| `_BaseColor` | Base color |
| `_MetalRough` | Roughness in green, metal in blue |
| `_Normal` | Normals in tangent space |

| Asset | Sets |
| --- | --- |
| Crate | `T_Crate` |
| FuelTank | `T_FuelTank` |
| Rover | `T_Rover_Body`, `T_Rover_Frame`, `T_Rover_Detail` |
| RoverWheel | `T_RoverWheel` |
| Lander | `T_Lander_Cabin`, `T_Lander_Descent`, `T_Lander_Detail` |

## Rover wheels

| Property | Value |
| --- | --- |
| Origin | The center of the wheel |
| Axle | Along X. The hub cap is on the +X side |
| Radius | 0.416 m to the ends of the treads, 0.40 m when it rolls |

The treads sink 1.6 cm into the ground.

These are the centers of the wheels, in meters. Left is the left side of the rover, which is +X in Blender.

| Wheel | X | Y | Z | Turn about Z |
| --- | --- | --- | --- | --- |
| Front left | +1.31 | -1.45 | 0.40 | 0° |
| Front right | -1.31 | -1.45 | 0.40 | 180° |
| Middle left | +1.31 | 0.00 | 0.40 | 0° |
| Middle right | -1.31 | 0.00 | 0.40 | 180° |
| Rear left | +1.31 | +1.45 | 0.40 | 0° |
| Rear right | -1.31 | +1.45 | 0.40 | 180° |

A wheel spins about its X axis. The right wheels have a turn of 180°, so that their hub caps are outside. They spin in the opposite direction. The motors, arms, shocks and fenders belong to `Rover.glb` and do not move.

The axes of the engine are X forward, Y right and Z up, in centimeters. There, the front left wheel is at (145, -131, 40), and the front right wheel is at (145, 131, 40).

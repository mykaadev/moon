# Outpost: art

The scene is a base on the Moon at dawn, in `Content/Scenes/Outpost`. This page tells you how the scene is made and how to add to it.

![The base from the start camera, with the habitat in the center](Images/Outpost_Start.png)

## Add a model

1. Make the model in Blender, with the axes of the [structures](../Art/Assets-Structures.md): Z is up, and the front is toward -Y.
2. Add the collision as nodes with the names in the next table.
3. Export a `.glb` file into `Content/Meshes`.
4. Put it in the scene, and add a **Collider 3D** with the shape **Mesh**.
5. If it has lamps, set the **Emissive Scale** of its mesh.

| Node name | Use |
| --- | --- |
| `COL_Box_` | A box for collision. The engine does not draw it |
| `COL_Hull_` | A convex shape for collision. The engine does not draw it |
| `PART_` | A part that moves |
| `_LOD1`, `_LOD2` | Simpler copies with one half and one quarter of the triangles. The engine selects one by its size on the screen |

Keep your changes in the script of the model in `Art/Blender`, so that you can make the model again.

## Rules for the scene

The game finds these things in the scene. Keep them:

| Thing | Rule |
| --- | --- |
| `Player Start` | The rover starts here, and faces the same direction. Without it, the rover starts at the origin |
| `Hangar Bay` | The place for the cargo. It is a child of `Hangar` |
| `Cargo` component | Each object that has it is cargo. The crates of the **Crate Stack** prefab have it |
| `Autopilot Route` | The points that the autopilot drives to |
| `Terrain` | It makes its own collision. Do not add a collider |
| Structures | Put the colliders on the structure or on its children, but not on both |
| Vehicles | Colliders on the `Vehicle` layer open the airlock hatch |

## Layout

Positions are in meters. The base is on flat ground, near the origin.

| Structure | Position (X, Y) | Direction |
| --- | --- | --- |
| Habitat | -14.8, -10.3 | -95° |
| Hangar | -11.1, 29.3 | -105° |
| Comms dish | 23, -4.5 | 28°, toward the Earth |
| Landing pad | 33.6, 12.5 | -40° |
| Lander | 34.2, 12.1 | 12° |
| Solar field, 6 arrays | near 4, -20.6 | 150°, toward the sun |
| Player start | -4, 4 | 28° |

Two tracks have no rocks: one for the survey, and one to the pad.

## Rocks

Three **Scatter** entities make approximately 21,000 rocks. The same seed always gives the same rocks.

| Scatter | Rocks for each m² | Area | Collision |
| --- | --- | --- | --- |
| `Rock Scatter` | 0.066 | 490 × 490 m, on slopes up to 38° | No |
| `Pebble Scatter` | 4.5 | 160 × 160 m around the base, in groups | No |
| `Boulder Scatter` | 0.00042 | 490 × 490 m, on slopes up to 30° | Yes |

The `Keep Out` entities keep rocks away from the base, the hangar, the pad and the tracks. When you add a structure outside them, add an **Area** around it.

To change the number of rocks for a test, start the game with `-scatter.Density=N`. 1 is the default, and 0 gives no rocks.

## Light

All lights use physical units.

| Light | Value | Notes |
| --- | --- | --- |
| Sun | 128,000 lux, white | 10° above the ground |
| Earthshine, a sky light | 2 nits, blue | The ground color is `#6B6966` |
| Spot on each light mast | 120,000 cd, 80° wide | In `LightMast.glb` |
| Hangar ceiling, 4 spots | 3,200 cd each | In `Hangar.glb` |
| Hangar door | 8,000 cd | In `Hangar.glb` |

Lamps must be brighter than sunlit paint, or they look gray. Set the **Emissive Scale** to 20 for a light mast, 5 for the pad and the lander, and 4 for the dish. This value changes how bright the lamp looks, and not the light that it gives.

The Earth is a sphere with its real size and distance: a radius of 6,371 km, 384,400 km away, 14° above the ground.

## Cameras

| Camera | Priority | Exposure range | Compensation | View |
| --- | --- | --- | --- | --- |
| `Start Camera` | 10 | 8 to 15 EV | -1 | The base |
| `Hangar Camera` | 0 | 2 to 15 EV | 0 | Out of the dark hangar |
| `Earth Camera` | -1 | 8 to 15 EV | 0 | The Earth above the base |
| `Plan Camera` | -2 | 8 to 15 EV | 0 | The base from above |

The camera with the highest priority shows. The camera of the game uses 9.5 to 16 EV with a compensation of -1. To look through a different one, type `camera Hangar Camera` in the console.

| | |
| --- | --- |
| ![The start camera](Images/Outpost_Start.png) | ![The hangar camera](Images/Outpost_Hangar.png) |
| ![The Earth camera](Images/Outpost_Earth.png) | ![The plan camera](Images/Outpost_Plan.png) |

## Assets

- [Structures](../Art/Assets-Structures.md): the habitat, the hangar, the solar array, the dish, the pad and the mast
- [Vehicles](../Art/Assets-Vehicles.md): the rover, the lander, the crate and the fuel tank
- [Ground](../Art/Assets-Ground.md): the terrain, the rocks, the boulders and the Earth

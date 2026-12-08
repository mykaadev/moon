# Outpost: art and layout

The scene `Content/Scenes/Outpost` is a lunar outpost at dawn. This page is what the gameplay side needs to know about it, and why it looks the way it does.

![The start camera](Images/Outpost_Start.png)

## For gameplay

| What | Where |
| --- | --- |
| `Player Start` | transform only, by the base's center at (-4 m, 4 m), facing 28° |
| `Terrain` | a `Terrain` component on `TerrainHeight.png`: the engine makes its chunk meshes and its height field collider as it starts, so **do not add a collider** at runtime |
| Gravity | the scene's `Physics3DSettings` sets the Moon's: (0, 0, -162) cm/s² |
| Parked rover | `Parked Rover` in the hangar is a static mesh on a hand-made box, 300 × 450 × 200 cm, wheels included; the drivable rover is yours to spawn |
| Crates | the `Crate Stack` prefab's crates are dynamic bodies, so the rover can push them |
| Collision from the art | every structure, vehicle, crate and fuel tank collides on the `COL_Box_` and `COL_Hull_` shapes exported with its art (`Collider3D` shape `Mesh`): the hangar's arch is ten slabs, a solar row one wedge down to the ground, the habitat a hull with its legs, stairs and the space under it |
| Levels of detail | every mesh but the Earth has simpler `_LOD1` and `_LOD2` nodes, its finished mesh reduced to a half and a quarter of its triangles, whole or piece by piece, whichever strays least (the hangar's levels stray 1.8 and 7.4 cm instead of 35 and 100); the engine picks one per copy by its error in pixels, so `show lod` colors them |
| Moving parts | the comms dish's `PART_Mount` and `PART_Dish`, and the habitat's `PART_Hatch`, which `Airlock`, a sensor in front of it, swings open while a collider on the `Vehicle` layer is inside |
| Cameras | `Start Camera` (priority 10) is the view. `Hangar Camera`, `Earth Camera` and `Plan Camera` have lower priorities; `camera <name>` in the console, or `-Exec="camera Hangar Camera"`, switches to one |

A camera the game spawns with a priority above 10 takes over the view.

The scatter is two lines: its types register with the game's other types in `FOutpostTypes::Register` (so the tests can load the scene too), and `MOutpostGame::OnStart` adds its subsystem. Keep them when the game class grows.

## Layout

All on the flat ground within 45 m of the origin, seen from the start camera at (-40 m, -30 m), looking along 40°:

| Structure | Where (m) | Faces | Why there |
| --- | --- | --- | --- |
| Habitat | (-14.8, -10.3) | -95° | the hero: center of the frame, airlock and stairs toward the camera |
| Hangar | (-11.1, 29.3) | -105° | rover bay opens toward the base and the camera |
| Solar field, 6 arrays | around (4, -20.6) | 150°, toward the sun | panel faces toward the camera, behind the habitat on the left |
| Comms dish | (23, -4.5) | 28°, toward the Earth | silhouetted against the sky between the habitat and the solar field |
| Landing pad and lander | (33.6, 12.5) | -40° | far enough out for a landing, under the Earth from the start area |
| Light masts A to D | around the habitat, hangar and pad | | they mark the base's edge |
| Crate stacks and tank racks | by the airlock, at the pad and in the hangar | | where cargo would wait |

Two tracks, the survey track along 42° and the pad track, are kept free of rocks by Clear `Area` strips, so the rover has roads.

## Rocks

Three `Scatter` entities place about 21,000 rocks, in the game and in the editor:

| Scatter | Density (per m²) | About | What |
| --- | --- | --- | --- |
| `Rock Scatter` | 0.066 | 12,000 | Rock01 to Rock06 over the whole 490 m map, none above 38°, three times as dense on the steepest crater walls, loosely clumped by a Noise rule |
| `Pebble Scatter` | 4.5 | 9,000 | small rocks in tight clumps within 80 m of the base, thinning to none at its edge |
| `Boulder Scatter` | 0.00042 | 140 | boulders that collide on their own mesh, four times as dense on the steepest slopes up to 30° |

Each is the engine's Scatter component (see the engine's Terrain page) and is the same every run for the same seed. Clear `Area` entities (circles, or strips along their forward axis) keep the base, the pad, the solar field, the hangar and the tracks clear; the base's thins the rocks over 10 m. `-scatter.Density=N` on the command line multiplies all three; `-scatter.Density=0` turns them off, `-scatter.Density=4.73` places about 100,000.

The editor places the rocks too, and places again the ones whose cell changed when a scatter's settings, an area or the terrain change; `show areas` outlines the areas on the ground. They are not saved in the scene, listed in the Outliner or selectable: a click on a rock selects its scatter.

## Light

Every value is a physical unit.

| Light | Value | Why |
| --- | --- | --- |
| Sun | 128,000 lux, white, 10° above the horizon from 150° | the solar constant at the Moon, with no atmosphere to tint or dim it. 10° gives low, long light; at 7° the ground was so much darker than the sun-facing walls that one exposure could not hold both |
| Earthshine (sky light) | 2 nits, blue, over ground of color #6B6966 (about 15%) | a nearly full Earth gives about 6 lux at night on the Moon; 2 nits gives up-facing shade a trace of blue. The ground sends back its share of the sun: 0.15 × 128,000 lux × sin 10° / π ≈ 1,050 nits, which lights walls (half of it) and undersides; shadows on the ground see only the black sky, so they are nearly black, as on the real Moon |
| Lamps | glTF emission × `Emissive Scale` | a light mast's lens with emission 20 is 13,660 nits, dimmer than sunlit white paint (~28,000). An LED floodlight is hundreds of thousands of nits, so masts get scale 20, the pad, lander and dish beacons 4 to 5 |
| Mast floods | one glTF spot light per mast, 120,000 cd, 80° wide, aimed as the floods are; `Emissive Scale` brightens only the lenses, never the light | six LED floods of about 20,000 lm each in a 60° to 80° beam; at 15 m that is about 500 lux, nothing beside the sun but a clear pool in the shadows |
| Hangar lamps | four 3,200 cd downlights, one per row of ceiling strips, and an 8,000 cd flood over the door, all glTF lights in `Hangar.glb` | about 150 to 300 lux on the floor, an ordinary hangar's light: from inside, the sunlit ground outside is 7 stops brighter |

The Earth is `Earth.glb` (radius 1 m) scaled to 6,371 km, placed 384,400 km away, 14° up along 28°: its real angular size, about 1.9°. It is lit by the same sun, so its phase is right for the time of day. The far depth buffer and drawing relative to the eye keep it sharp at that distance; at 384,400 km a float's step is about 40 m, which nothing can see.

## Exposure

| Camera | Range (EV) | Compensation | Why |
| --- | --- | --- | --- |
| Start Camera | 8 to 15 | -1 | the black sky is left out of the measurement, so the image is metered on ground and walls; -1 keeps the sunlit habitat from clipping while its shaded end still reads |
| Hangar Camera | 2 to 15 | 0 | the wide range lets it open up for the dark bay and close again for the bright doorway |
| Earth Camera, Plan Camera | 8 to 15 | 0 | |

## Shadows and bloom

- The sun is low and from the side, so every rock, mast and structure throws a long shadow across the camera's view.
- The hangar's bay is in shadow, so the hangar camera shows exposure opening up.
- The lamps are 10 to 20 times brighter than the paint around them, so bloom gives them a glow.

## Screenshots

| | |
| --- | --- |
| ![Start](Images/Outpost_Start.png) | ![Hangar](Images/Outpost_Hangar.png) |
| ![Earth](Images/Outpost_Earth.png) | ![Plan](Images/Outpost_Plan.png) |

`Images/Outpost_Rocks100k.png` is the start camera with about 100,000 rocks (`-scatter.Density=4.73`).

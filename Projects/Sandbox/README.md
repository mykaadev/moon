# Sandbox

Sandbox tests the engine. It has a scene for each engine feature, and most scenes have enough objects to make the engine work hard. Use it to try a feature or to measure its speed.

## Run it

```bat
Engine\Build.bat --project Projects\Sandbox --run
```

You can also open **Sandbox** in the Launcher. Press `Tab` and select a scene.

## Controls

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Open or close the scene menu | `Tab` | `Start` |
| Quit | `Escape` | `Back` |
| Fly the camera | `W`, `A`, `S`, `D` | Left stick |
| Fly down or up | `Q` or `E` | Left or right shoulder |
| Turn the camera | Arrow keys | Right stick |
| Fly faster | `Shift` | Right trigger |
| Move the square | Arrow keys or `W`, `A`, `S`, `D` | Left stick |
| Change the color of the square | `Space` | `South` (A) |
| Developer panels | `F1` | |
| Console | `` ` `` | |

The square is only in `Input/Square`, which has no camera. The camera stands still in the `Atmosphere` scenes, in `Materials/BlockoutColors`, in `Materials/ImageMaterial` and in `Physics2D/BouncingCrates`.

## Measure the scenes

This command runs each scene whose name contains `Shadows` for 5 seconds, without a window:

```sh
Projects/Sandbox/Binaries/Development/Sandbox -Offscreen -BenchmarkScenes=5 -Only=Shadows
```

The reports go into a new folder in `Saved/Benchmarks`.

| Option | Effect |
| --- | --- |
| `-Open=Feature/Name` | Start in one scene |
| `-SceneMenu` | Start with the scene menu open |
| `-BenchmarkScenes=S` | Measure the scenes for S seconds each. The default is 5 |
| `-Only=Text` | Measure only the scenes whose name contains the text |
| `-Compare=Folder` | Compare the results with the reports of an earlier run. The path starts at the project folder |
| `-Offscreen` | Run without a window |

## Scenes

| Scene | What it has |
| --- | --- |
| `Animation/Characters` | A character in each of its clips, and one of glass |
| `Animation/CharacterCrowd` | 200 characters that walk |
| `Animation/CharacterGraph`, `BlendedPoses` | A character that you move with an animation graph, which also blends poses |
| `Assets/Loading` | One copy of most models. The benchmark also measures the cook, and the load from source files |
| `Assets/MeshSwap` | 6,000 objects, of which 600 change their mesh in each step |
| `Atmosphere/Noon`, `LowSun`, `Sunset`, `Dusk`, `OpenSky` | The sky at different times of the day |
| `Atmosphere/CloudsDay`, `CloudsSunset` | Clouds by day and at sunset |
| `Atmosphere/NightMoon`, `NightStars`, `NightSpace` | The moon and the stars, from the ground and from space |
| `Atmosphere/Fog...` | Fog in a valley, between walls, with and without light shafts, without a sky, and from space |
| `Atmosphere/Fog2D` | Fog in a 2D scene |
| `Atmosphere/Meadow` | 500,000 tufts of grass in the wind, on a square of 810 m |
| `Atmosphere/TallGrass` | Grass that gives way to a character |
| `Atmosphere/Wilderness` | Woods, bushes and grass on a square of 400 m, with walkers that push the grass aside |
| `Atmosphere/Wind`, `WindAroundWalls` | Wind over a meadow, and around walls, a house and a rock |
| `Audio/Rooms` | Sounds with walls: a bell with an echo, a hall that rings, a hut and a pool that muffle |
| `Audio/SoundSwarm` | 64 sound loops, and 16 short sounds in each step |
| `Cloth/Cloths` | A flag, curtains, washing, a tablecloth and a cape |
| `CullingAndLod/CrateField` | 10,000 crates, pillars and spheres on a square of 400 m |
| `CullingAndLod/OcclusionWall` | The same field, behind a wall |
| `Effects/...` | Particles: a campfire, fireworks, an explosion, rain, ribbons, collisions, effects in 2D, and a storm of 100,000 to measure |
| `Flows/Gate` | Flows that run doors, a talk and a gate |
| `Input/Square` | A square that you move |
| `Lights/Bumps2D`, `BumpyTiles2D` | Sprites and tiles with normal maps, between lamps |
| `Lights/LightField` | 1,024 point lights over 4,096 crates, seen from low above |
| `Lights/LocalLights` | Point and spot lights |
| `Lights/ManyLights` | 256 point lights |
| `Lights/SkyLight` | The sky light |
| `Lights/Street2D` | A 2D street at night: lights on sprites, shadows, banners of cloth, a fire and a radio |
| `Materials/BlockoutColors` | Each color of the Blockout module, and its grid on ramps, a ball and a turned wall |
| `Materials/Fence` | A material with holes |
| `Materials/GraphHolesAndGlass` | Materials with holes and one of glass, made of nodes |
| `Materials/ImageMaterial` | A material made of images, on a ball, a box, a cylinder and the ground |
| `Materials/MaterialGraph` | Materials made of nodes |
| `Materials/MaterialProbes` | Shapes and cards with different materials |
| `Materials/MaterialSample` | A material with each type of image |
| `Materials/NormalMap` | A normal image |
| `Physics2D/BouncingCrates` | 3,000 bodies between four walls |
| `Physics2D/Courtyard` | A 2D character that you move, seen from above |
| `Physics2D/Platforms` | A 2D character that you move, seen from the side, with stairs, a ramp, a hill, crates, ledges to jump through, a chain to swing and a moving platform |
| `Physics2D/TileLevel` | A level of tiles with slopes, for a 2D character that you move |
| `Physics3D/CrateStacks` | 200 stacks of 10 crates that fall |
| `Rendering/DepthCheck` | A post process that reads the scene's depth and checks it. Green is right, blue has nothing, and other colors are wrong |
| `Rendering/GlassAndWater` | Panes of glass and a pool, with things behind and in them |
| `Rendering/GlassLayers` | Panes of glass behind each other, and in the water of a pool |
| `Rendering/LightReference` | A reference to compare light with |
| `Rendering/SphereField` | 2,500 spheres with many triangles |
| `Selene/ClusterField` | 4,000 copies of a rock with a million triangles, which code makes at the start |
| `Selene/ClusterCulling` | Which clusters the engine skips and why, seen from the side |
| `Selene/Clusters` | 24 cliffs of 130,000 triangles, with crates behind them |
| `Selene/GiantRocks` | 64 large rocks with a million triangles each, with the camera between them |
| `Selene/MicroDetail` | 900 rocks with a million triangles each, close behind each other. Most triangles are about as large as a pixel |
| `Selene/Shapes` | Open, mirrored, stretched and flat meshes in clusters |
| `Selene/Shimmer` | Wires, a fence and small rocks, which flicker without smooth edges |
| `Selene/SmallMeshes` | 10,000 boulders of 2,000 triangles |
| `Shadows/CellSwitchShadow` | A shadow that changes with its image |
| `Shadows/CutoutShadow` | The shadow of a material with holes |
| `Shadows/MovingCasters` | 2,500 objects that move and cast shadows |
| `Shadows/TurningSun` | A sun that turns over 2,500 objects, so all shadows are drawn in each frame |
| `Terrain/CavesAndArches` | A hill with a tunnel, a cave, a cellar and an arch |
| `Terrain/Hills` | A terrain of 400 m |
| `Terrain/LakeAndRiver` | A lake, a river, and a stream that falls into a pool |
| `Terrain/PaintedMap` | A brush that paints an image made in code, on a terrain and on a ball |
| `Terrain/RoadAndHills` | Hills, a road and painted surfaces that modifiers make |
| `Terrain/Floating`, `Floating2D` | Crates and rafts that float down a river and on a lake, in 3D and in 2D |
| `Terrain/Water2D`, `Water2DAbove` | Water in 2D, seen from the side and from above |
| `UI/NameTags` | 2,500 name tags, with 500 objects that move |
| `Views/ViewTour` | Many debug views, one after the other |
| `World/Churn` | 10,000 objects, of which 500 are replaced in each step |

## Add a scene

1. In the editor, save a new scene as `Content/Scenes/<Feature>/<Name>`.
2. Add a camera with a **Free Camera** behavior.
3. Add an entity with a **Stress Grid** behavior, and set its mesh and count.

The scene shows in the scene menu and in the benchmarks.

## Behaviors

| Behavior | What it does |
| --- | --- |
| **Stress Grid** | Puts many copies of a mesh on a grid. It can move, replace or light them, or give them bodies |
| **Rock Field** | Makes a very detailed rock in code, and puts many copies of it on a field |
| **Painted Map** | Paints an image made in code with a brush that goes around, and shows it on its terrain and on a ball |
| **Sound Swarm** | Plays loops and short sounds at the copies of the grid |
| **Name Tag Load** | Puts a name tag and a bar above copies of the grid |
| **Camera Path** | Moves the camera during a benchmark |
| **View Tour** | Runs a list of console commands, one after the other |
| **Cell Switch** | Changes the image cell of a mesh after a time |
| **Turntable** | Turns its entity |

### Stress Grid

| Property | Default | Meaning |
| --- | --- | --- |
| `Mesh` | empty | The mesh of the copies |
| `AlternateMesh` | empty | The mesh of each second copy |
| `AccentMesh` | empty | The mesh of the `Accents` copies |
| `Accents` | 0 | Copies that show `AccentMesh` |
| `Count` | 1000 | Copies in total |
| `Size` | 40000 cm | Side of the square that the copies fill |
| `Levels` | 1 | Copies on top of each other at each place |
| `LevelHeight` | 100 cm | Distance between the levels |
| `Bodies` | `None` | `Body2D` or `Body3D` gives each copy a physics body |
| `BodySize` | 100 cm | Side of each 2D body |
| `BodySpeed` | 0 cm/s | Speed of each body at the start |
| `Moving` | 0 | Copies that move up and down |
| `Churn` | 0 | Copies that are replaced in each step |
| `Swaps` | 0 | Copies that change their mesh in each step |
| `Lights` | 0 | Copies with a point light above |
| `LightIntensity` | 100 cd | Brightness of each light |
| `LightRange` | 600 cm | Range of each light |
| `LightHeight` | 150 cm | Height of each light above its copy |

### Other behaviors

| Behavior | Property | Default | Meaning |
| --- | --- | --- | --- |
| **Rock Field** | `Side` | 289 | Squares along the edge of each of the rock's six sides. 289 makes a million triangles |
| | `Count` | 4000 | Rocks on the field |
| | `Size` | 100000 cm | Side of the field |
| | `Scale` | 1 | How many times larger than the rock each copy is, on average |
| **Painted Map** | `Size` | 2048 | Pixels along each side of the image |
| | `Radius` | 160 px | Radius of the brush |
| | `bSharpPixels` | off | Shows the pixels with sharp edges |
| **Sound Swarm** | `LoopSound`, `ShotSound` | empty | The sounds |
| | `Loops` | 0 | Loops that play at the same time |
| | `Shots` | 0 | Short sounds that start in each step |
| **Name Tag Load** | `Tags` | 0 | Copies with a name tag |
| **Camera Path** | `Velocity` | 1000 cm/s forward | Speed and direction of the camera |
| **View Tour** | `Commands` | empty | The console commands |
| | `Seconds` | 1 s | Time for each command |
| **Cell Switch** | `Cell` | 1 | The image cell to show |
| | `AfterSeconds` | 1 s | Time before the change |
| **Turntable** | `DegreesPerSecond` | 10° | How far it turns in each second |

Put **Sound Swarm** and **Name Tag Load** on the same entity as a **Stress Grid**.

## Where things are

| Folder | Content |
| --- | --- |
| `Source/Sandbox/Private/Game` | The game class, the scene menu and the name tags |
| `Source/Sandbox/Private/Behaviors` | The behaviors |
| `Source/Sandbox/Private/Benchmarks` | The benchmark of all scenes |
| `Source/Sandbox/Private/Commands` | A command of the project, which the editor also shows in its menus |
| `Source/Sandbox/Private/Data` | A struct for data assets |
| `Source/Sandbox/Private/PostProcesses` | A post process that reads the depth |
| `Source/Sandbox/Private/Widgets` | A round gauge, as an example of your own widget |
| `Source/Sandbox/Tests` | The tests |
| `Content` | The [assets](Content/README.md) |

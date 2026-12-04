# Outpost

A lunar outpost at dawn. Drive a six-wheeled rover around the base, and push the cargo crates into the hangar bay; the clock runs until the last one is in. The rules and the tuning values are in the [one-page design](Docs/GameDesign.md).

![Outpost: the rover on its autopilot, with the habitat, the hangar and a solar array ahead](Docs/Images/Play.png)

It is the 3D showcase of the engine: meshes and physical light, a height-field terrain, the 3D physics with wheel joints, a chase camera, input actions, a HUD in the game UI widgets, and prefabs over a scene made by a level designer.

## Play

```sh
Engine/Build.sh --project Projects/Outpost --run
```

Or open **Outpost** in the Launcher.

| Keyboard | Gamepad | Action |
| --- | --- | --- |
| W / S or Up / Down | right / left trigger | drive; brake, then reverse |
| A / D or Left / Right | left stick | steer |
| Space | East (B) | handbrake |
| R | North (Y) | put the rover back on its wheels |
| P | Start | photo mode on and off |
| W A S D | left stick | photo mode: fly |
| Q / E | left / right shoulder | photo mode: down, up |
| arrows | right stick | photo mode: look |
| Left Shift | right trigger | photo mode: fly faster |
| F1 | | developer overlay, with the Outpost panel (not in Shipping builds) |
| ` | | the console (not in Shipping builds); `show colliders` draws the collision shapes, `show outpost.route` the autopilot's route |
| Escape | Back | quit |

Tips: the compass at the top marks the base and the bay. Hit a crate slowly, or it tumbles away; a crate on the rover's nose slides off in a sharp turn.

## Command-line options

| Option | Effect |
| --- | --- |
| `-Autopilot` | the rover drives its route round the base by itself, lap after lap (not in Shipping builds) |
| `-Crates=N` | drops N more crates in a pile beside the base, as a stress test of the physics; they count as cargo too |
| `-Benchmark=S` | the engine's benchmark for S seconds of game time, with the rover on its autopilot |

With the options every game has, they make automated runs. A benchmark takes one fixed step a frame, so frame counts are game time: the picture above is 52 seconds into the route.

```sh
SDL_VIDEO_DRIVER=offscreen Projects/Outpost/Binaries/Development/Outpost -Benchmark=120 -ExitAfterFrames=3120 -Screenshot=Play.png
```

On an RTX 4060, a Development build runs the base at over 2,000 frames per second; with `-Crates=1000` at about 190, with `-Crates=4000` at about 47. The physics takes 2.3 ms a frame for 4,000 crates; the rest is drawing 7.6 million triangles of crates.

## The scene and the game

The level designer owns `Content/Scenes/` and lays out the base. The game reads the scene, and agrees with it on this:

- **Player Start:** the rover starts at the entity named `Player Start`, facing where it faces (turned only about up). Without one, it starts at the **Fallback Start** of the Outpost Game settings, as the origin holds the habitat.
- **Terrain:** the entity that shows the terrain mesh gets its height-field collider from the game, unless the scene gives it one.
- **Props by mesh:** every entity that shows the mesh of a child of the `PropPhysics` prefab, and has no collider of its own, gets that child's Body 3D, Collider 3D and Cargo, and copies of the parts under it. So a crate placed in the scene is loose cargo, a fuel tank is loose, buildings, the lander, the landing pad and the boulders are solid, and the hangar gets its walls, floor, apron and delivery bay. The small rocks get nothing: the rover drives through them.
- **Gravity:** a scene without Physics 3D in its World Settings gets the Moon's, 1.62 m/s².
- **Camera:** the chase camera takes the lens and the exposure of the scene's camera, with a higher priority.

## Code

| Folder | Holds |
| --- | --- |
| `Game/` | `MOutpostGame`: sets the scene up, switches between driving and photo mode, draws the HUD |
| `Setup/` | the Outpost Game settings, and `FOutpostSetup`, which turns a loaded scene into a place to drive |
| `Rover/` | `MRoverController`: the six wheel motors, steering and brakes from the controls; `MRoverAutopilot`: drives a route for automated runs and tests |
| `Delivery/` | the Cargo component, `MDeliveryBay` on the bay's sensor, and `MCargoDelivery`, the job's count and clock |
| `Camera/` | `MChaseCamera` and `MPhotoMode`, two behaviors on one camera |
| `Hud/` | `SOutpostHud`: the widget file's HUD, and the compass and the bay marker it draws itself |
| `Tests/` | the rover on flat ground, delivery, and the autopilot's route |

## Content

`Content/Prefabs/Game/OutpostGame.prefab` holds the **Outpost Game** settings, which name the other prefabs, the input actions and the HUD; the game finds it as the one prefab whose root has them. `Rover/` is the rover with its six wheels, `Camera/` the chase camera, `Props/` the crate, the fuel tank and the prop physics, `Autopilot/` the route. The input actions are in `Content/Input/Outpost.input`, the HUD in `Content/UI/`. The meshes are made in Blender by the scripts in `Art/Blender`. The font is JetBrains Mono Bold, under the SIL Open Font License (`Content/UI/Fonts/JetBrainsMono-OFL.txt`).

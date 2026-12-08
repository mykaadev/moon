# Outpost

A lunar outpost at dawn. Drive a six-wheeled rover around the base, and push the cargo crates into the hangar bay; the clock runs until the last one is in. The rules and the tuning values are in the [one-page design](Docs/GameDesign.md).

![Outpost: the rover on its autopilot, heading north past the tank racks toward the landing pad, with the comms dish and the solar field on the left](Docs/Images/Play.png)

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
| `-Crates=N` | drops N more crates in a pile north-east of the hangar, as a stress test of the physics; they count as cargo too |
| `-Benchmark=S` | the engine's benchmark for S seconds of game time, with the rover on its autopilot |

With the options every game has, they make automated runs. A benchmark takes one fixed step a frame, so frame counts are game time: the picture above is 45 seconds into the run, near the end of the first lap.

```sh
SDL_VIDEO_DRIVER=offscreen Projects/Outpost/Binaries/Development/Outpost -Benchmark=120 -ExitAfterFrames=2700 -Screenshot=Play.png
```

On an RTX 4060, a Development build runs `-Benchmark=120` on the finished scene, with its 21,000 scattered rocks and the sun's shadows, at an average of 1.15 ms a frame (about 870 fps: 0.09 ms of fixed steps, 0.89 ms of rendering), and 0.92 ms with `-scatter.Density=0`. `-Crates=1000` averages 1.30 ms; `-Crates=4000` averages 2.89 ms, 1.37 ms of it physics, with slow frames up to 7.5 ms while the pile settles. These were measured offscreen at 1280x720 on a shared, busy machine.

## The scene and the game

The level designer owns `Content/Scenes/` and lays out the base; the layout and the light are described in [Docs/Art.md](Docs/Art.md). The scene is the one place where things are and what they collide with: the game adds no colliders to it. The game and the scene agree on this:

- **Player Start:** the rover starts at the entity named `Player Start`, facing where it faces (turned only about up). The Outpost scene's stands at (-4, 4) m, facing 28°. Without one, the rover starts at the origin facing +X, and the game logs a warning.
- **Collision and gravity:** every structure carries its own colliders, on itself or on entities under it, never both (a sensor under it does not count); the terrain carries its height field; the World Settings carry the Moon's gravity, 1.62 m/s². A test checks the first rule on the shipped scene. The small rocks have no collision: the rover drives through them.
- **Cargo:** anything with the **Cargo** component. The crates of the `Crate Stack` prefab have it, so every stack the level designer places is cargo. A stack that already stands in a bay when the game starts, such as the hangar's own, is stock: it stops being cargo and does not count.
- **Delivery bay:** the `Hangar Bay` prefab, placed under the `Hangar` entity at its origin. It holds only the sensor with the **Delivery Bay** behavior; the hangar collides on the `COL_` boxes of its art. Without a bay, the game logs a warning, and nothing can be delivered.
- **Camera:** the chase camera takes the lens of the scene's camera, with a higher priority, and keeps its own exposure: EV 9.5 to 16, one stop under the meter, so the sunlit paint and ground hold their detail with the shadows in the frame.
- **Autopilot route:** the points of the scene's `Autopilot Route` entity run along the survey track from the start, round the north end of the solar field, past the habitat and its airlock, in front of the hangar door and back; a test drives it once round in the shipped scene.

## Code

| Folder | Holds |
| --- | --- |
| `Game/` | `MOutpostGame`: sets the scene up, switches between driving and photo mode, draws the HUD |
| `Setup/` | the game settings struct, and `FOutpostSetup`, which turns a loaded scene into a place to drive |
| `Rover/` | `MRoverController`: the six wheel motors, steering and brakes from the controls; `MRoverAutopilot`: drives a route for automated runs and tests |
| `Delivery/` | the Cargo component, `MDeliveryBay` on the bay's sensor, and `MCargoDelivery`, the job's count, stock and clock |
| `Habitat/` | `MAirlockHatch`, on a sensor before the airlock: swings the habitat's `PART_Hatch` open as a vehicle comes near |
| `Camera/` | `MChaseCamera`, which shares the camera with the engine's `MFreeCamera` for photo mode |
| `Hud/` | `SOutpostHud`: the widget file's HUD, with the marker over the bay, and the compass it draws itself |
| `Tests/` | the rover on flat ground, delivery and stock, and, on the shipped scene, its colliders, its cargo and bay, and the autopilot's route |

## Content

`Content/Settings/Outpost.toml` holds the game settings, which name the prefabs, the input actions and the HUD; `Outpost.project` names it, and Project Settings edits it. `Rover/` is the rover with its six wheels, `Camera/` the chase camera, `Hangar/` the hangar bay, `CrateStack/` and `TankRack/` the stacks the level designer places, `Props/` the crate that `-Crates` drops. The input actions are in `Content/Input/Outpost.input`, the HUD in `Content/UI/`. The meshes are made in Blender by the scripts in `Art/Blender`. `Tests/Golden/OutpostLook` is a golden-image test of the look from the hangar, with time stopped: probes on the sunlit fuel tank, the sunlit ground and the shaded hangar floor catch a change in the light. The font is JetBrains Mono Bold, under the SIL Open Font License (`Content/UI/Fonts/JetBrainsMono-OFL.txt`).

# Outpost

Outpost is a small 3D game. You drive a rover with six wheels at a base on the Moon, and push cargo crates into the hangar. It is the 3D sample game of `moon`.

![The rover drives past the base, with the comms dish and the solar field on the left](Docs/Images/Play.png)

## Run it

```sh
Engine/Build.sh --project Projects/Outpost --run
```

You can also open **Outpost** in the Launcher.

## Controls

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Drive forward | `W` or `Up` | Right trigger |
| Brake, then reverse | `S` or `Down` | Left trigger |
| Steer | `A` and `D`, or `Left` and `Right` | Left stick |
| Handbrake | `Space` | `East` (B) |
| Put the rover back on its wheels | `R` | `North` (Y) |
| Photo mode on or off | `P` | `Start` |
| Quit | `Escape` | `Back` |
| Developer panels | `F1` | |
| Console | `` ` `` | |

Shipping builds do not have the developer panels or the console.

In photo mode, the camera flies freely:

| Action | Keyboard | Gamepad |
| --- | --- | --- |
| Fly | `W`, `A`, `S`, `D` | Left stick |
| Fly down or up | `Q` or `E` | Left or right shoulder |
| Turn | Arrow keys | Right stick |
| Fly faster | `Left Shift` | Right trigger |

## How to play

1. Find a crate. One stack is near the airlock, and one is near the landing pad.
2. Push the crate slowly with the front of the rover.
3. Push it into the hangar. It becomes green, and the counter goes up.

The clock stops after the last crate. The compass at the top shows the direction of the base and the hangar. The [game design](Docs/GameDesign.md) has all the rules and values.

## Command line

| Option | Effect |
| --- | --- |
| `-Autopilot` | The rover drives a route around the base by itself. Not in Shipping builds |
| `-Crates=N` | Drop N more crates near the hangar, to test the physics. The maximum is 20,000 |
| `-Benchmark=S` | Measure the speed of the game for S seconds, with the rover on its autopilot |

## Console commands

| Command | Effect |
| --- | --- |
| `show colliders` | Show the collision shapes |
| `show outpost.route` | Show the route of the autopilot |
| `show lod` | Color each mesh by its level of detail |
| `show areas` | Show the areas that have no rocks |
| `camera Hangar Camera` | Look through a camera of the scene |

## What it shows

| Feature | Where to look |
| --- | --- |
| Meshes, light and shadows | `Content/Scenes/Outpost/Outpost.scene` |
| Terrain and scattered rocks | The entities in the **Ground** folder of the scene |
| Wheels with suspension and motors | `Content/Prefabs/Rover` |
| A camera that follows the player | `MChaseCamera` |
| A sensor that starts an action | `MDeliveryBay` and `MAirlockHatch` |
| Parts of a mesh that move | `MDishSweep` and `MAirlockHatch` |
| Input actions | `Content/Input/Outpost.input` |
| Game UI | `Content/UI` |
| Game settings in a file | `Content/Settings/Outpost.toml` |

## Where things are

| Folder | Content |
| --- | --- |
| `Source/Outpost/Private/Game` | The game class |
| `Source/Outpost/Private/Setup` | The code that puts the rover and the camera in the scene |
| `Source/Outpost/Private/Rover` | The rover and its autopilot |
| `Source/Outpost/Private/Delivery` | The cargo, the bay, the count and the clock |
| `Source/Outpost/Private/Camera` | The camera |
| `Source/Outpost/Private/Habitat`, `Comms` | The airlock hatch and the dish |
| `Source/Outpost/Private/Hud` | The HUD and the compass |
| `Source/Outpost/Tests` | The tests |
| `Content` | The assets |
| `Art/Blender` | The Blender scripts that make the models |

To change the scene, read [Art](Docs/Art.md).

The asset catalog has three parts: [structures](Art/Assets-Structures.md), [vehicles](Art/Assets-Vehicles.md) and [ground](Art/Assets-Ground.md).

## Credits

The font is JetBrains Mono Bold, under the SIL Open Font License. The license is in `Content/UI/Fonts/JetBrainsMono-OFL.txt`.

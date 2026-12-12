# Moon Miner

Moon Miner is a small 2D game. You fly a ship, mine moon rocks, and bring the ore to your base before the oxygen is empty. It is the 2D sample game of `moon`.

![A ship near a moon rock, with the oxygen, ore and score at the top](Docs/Images/Play.png)

## Run it

```sh
Engine/Build.sh --project Projects/MoonMiner --run
```

You can also open **MoonMiner** in the Launcher.

## Controls

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Thrust | `W` or `Up` | Right trigger or `South` (A) |
| Turn | `A` and `D`, or `Left` and `Right` | Left stick |
| Brake | `S` or `Down` | Left trigger or `East` (B) |
| Mine the nearest rock | Hold `Space`, the left mouse button, or `F` | Hold `West` (X) |
| Move in a menu | `W` and `S`, or `Up` and `Down` | D-pad up and down |
| Start, or select a menu button | `Enter` | `Start` or `South` (A) |
| Quit | `Escape` | `Back` |
| Developer panels | `F1` | |
| Console | `` ` `` | |

Shipping builds do not have the developer panels or the console.

## How to play

1. Press `Enter` to start a run.
2. Fly near a rock and hold `Space` to take its ore.
3. Fly back into the ring around the base. The base takes your ore and fills your oxygen.

A run takes 3 minutes or less. The arrow at the edge of the screen points to the base. The [game design](Docs/GameDesign.md) has all the rules and values.

## Command line

| Option | Effect |
| --- | --- |
| `-Play` | Start a run immediately, without the title screen |
| `-Seed=N` | Set the seed of the first run. The same seed makes the same field |
| `-Autopilot` | The ship plays by itself. Not in Shipping builds |
| `-Rocks=N` | Set the number of rocks. The field grows with more rocks |
| `-Debris=N` | Set the number of pieces of debris |

This command measures the speed of the game for 30 seconds, with the ship on its autopilot:

```sh
Projects/MoonMiner/Binaries/Development/MoonMiner -Benchmark=30 -Rocks=5000 -Debris=2000
```

## Console commands

| Command | Effect |
| --- | --- |
| `give ore 20` | Put 20 ore in the ship |
| `show colliders` | Show the collision shapes |

## What it shows

| Feature | Where to look |
| --- | --- |
| Behaviors | `MShipController`, `MMiningLaser`, `MRock`, `MDebris`, `MBase` |
| A subsystem that holds the rules | `MMiningRun` |
| Prefabs that the game spawns | `Content/Prefabs` |
| 2D physics | The ship, the rocks and the debris |
| Input actions | `Content/Input/MoonMiner.input` |
| Game UI | `Content/UI` |
| Save games | `MMoonMinerRecords`, which keeps the best score |

## Where things are

| Folder | Content |
| --- | --- |
| `Source/MoonMiner/Private/Game` | The game class: the title, the run and the end screen |
| `Source/MoonMiner/Private/Run` | The run and its rules |
| `Source/MoonMiner/Private/Ship` | The controls, the laser and the engine flames |
| `Source/MoonMiner/Private/Rocks`, `Debris`, `Base` | One behavior for each type of object |
| `Source/MoonMiner/Private/Hud`, `Look` | The screens, the camera and the effects |
| `Source/MoonMiner/Private/Records` | The best score |
| `Source/MoonMiner/Private/Autopilot` | The pilot for tests and benchmarks |
| `Source/MoonMiner/Tests` | The tests |
| `Content` | The [assets](Content/README.md) |

To change the game without code, open `Content/Scenes/Moon/Moon.scene` in the editor. The **Mining Run** group of its World Settings has the prefabs and the rules.

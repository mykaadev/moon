# Moon Miner

Mine moon rocks, dodge debris, and bring the ore home before the oxygen runs out. A run lasts at most three minutes; the score is the ore that you bank. The rules and the tuning values are in the [one-page design](Docs/GameDesign.md).

![Moon Miner: the ship carries 11 ore next to a moon rock](Docs/Images/Play.png)

It is the example game of the engine: it grows to use every engine feature, from behaviors and prefabs to physics, sounds, game UI and save games.

## Play

```sh
Engine/Build.sh --project Projects/MoonMiner --run
```

Or open **MoonMiner** in the Launcher.

| Keyboard and mouse | Gamepad | Action |
| --- | --- | --- |
| W or Up | right trigger or South (A) | thrust |
| A / D or Left / Right | left stick | turn |
| S or Down | left trigger or East (B) | brake |
| Space, left mouse button, or F held a moment | West (X) | mine the rock in range |
| Enter | Start or South (A) | start, or play again |
| F1 | | developer overlay: menu bar, the Moon Miner panel, Stats, Output Log, Insights and Input (not in Shipping builds) |
| ` | | the console (not in Shipping builds); `show colliders` draws the collision circles, `give ore 20` fills the hold |
| Escape | Back | quit |

Tips: the arrow at the screen edge points home. Rocks far from the base hold more ore. Ore in the ship is lost when the run ends; only banked ore counts.

## Command-line options

| Option | Effect |
| --- | --- |
| `-Play` | start a run at once, without the title screen |
| `-Seed=N` | the seed of the first run; the same seed gives the same field |
| `-Autopilot` | the ship flies and mines by itself (not in Shipping builds) |
| `-Rocks=N` | N rocks; the field grows with them, so they stay as far apart |
| `-Debris=N` | N pieces of debris |

With the options every game has, they make automated runs, for example a screenshot after ten seconds of play:

```sh
Projects/MoonMiner/Binaries/Debug/MoonMiner -Play -Autopilot -ExitAfterFrames=600 -Screenshot=Play.png
```

As a benchmark, the ship flies itself without running out of oxygen, run after run. On an RTX 4060, a Development build plays 5,000 rocks and 2,000 pieces of debris (12,000 entities) at about 105 frames per second:

```sh
Projects/MoonMiner/Binaries/Development/MoonMiner -Benchmark=30 -Rocks=5000 -Debris=2000
```

## Code

| Folder | Holds |
| --- | --- |
| `Run/` | `MMiningRun`, the run as a world subsystem, and `FMiningRules`: start, score, oxygen, the end |
| `Ship/`, `Rocks/`, `Debris/`, `Base/` | the behaviors on each kind of entity: `MShipController`, `MMiningLaser`, three `MThrusterFlame`s on the ship, `MRock`, `MDebris`, `MBase` |
| `Look/` | the HUD and the screens |
| `Records/` | the best score, kept in a save game |
| `Autopilot/` | `FMiningAutopilot`: flies the ship for automated runs and tests |
| `Tests/` | the rules against the numbers of the design |

## Content

`Content/Scenes/Moon/Moon.scene` is the startup scene. Its **Mining Run** settings in World Settings name the prefabs that a run places and hold the rules' numbers. The sprites and sounds are original. The font is JetBrains Mono Bold, under the SIL Open Font License (`Content/Fonts/JetBrainsMono-OFL.txt`). Guide [3. Adding Content](../../Engine/Docs/Guides/03-AddingContent.md) shows how assets work.

# Moon Miner

Mine moon rocks, dodge debris, and bring the ore home before the oxygen runs out. A run lasts at most three minutes; the score is the ore that you bank. The rules and the tuning values are in the [one-page design](Docs/GameDesign.md).

![Moon Miner: the ship carries 11 ore next to a moon rock](Docs/Images/Play.png)

It is the first game made with the engine (roadmap step 1). It shows sprites, text, a camera that follows the player, game states, circle collision, and content that is referenced by asset id.

## Play

```sh
Engine/Build.sh --project Projects/MoonMiner --run
```

Or open **MoonMiner** in the Launcher.

| Key | Action |
| --- | --- |
| W or Up | thrust |
| A / D or Left / Right | turn |
| S or Down | brake |
| Space (hold) | mine the rock in range |
| Enter | start, or play again |
| F1 | developer overlay: menu bar, the Moon Miner panel, Stats, Output Log and Insights (not in Shipping builds) |
| ` | the console (not in Shipping builds); `show colliders` draws the collision circles |
| Escape | quit |

Tips: the arrow at the screen edge points home. Rocks far from the base hold more ore. Ore in the ship is lost when the run ends; only banked ore counts.

## Command-line options

| Option | Effect |
| --- | --- |
| `-Play` | start a run at once, without the title screen |
| `-Seed=N` | the seed of the first run; the same seed gives the same field |
| `-Autopilot` | the ship flies and mines by itself (not in Shipping builds) |

With the options every game has, they make automated runs, for example a screenshot after ten seconds of play:

```sh
Projects/MoonMiner/Binaries/Debug/MoonMiner -Play -Autopilot -ExitAfterFrames=600 -Screenshot=Play.png
```

## Code

| File | Holds |
| --- | --- |
| `Public/MiningRun.h` | `FMiningRun`: the rules. The ship, rocks, debris, oxygen, time and score. No keys, no drawing |
| `Public/MiningAutopilot.h` | `FMiningAutopilot`: flies the ship for automated runs and tests |
| `Private/MoonMinerGame.cpp` | `MMoonMinerGame`: the screens, the keys, the camera, the drawing and the HUD |
| `Private/MoonMinerContent.h` | `FMoonMinerContent`: loads the sprites and fonts that `Content/GameData.toml` names |
| `Tests/MiningRunTests.cpp` | the rules against the numbers of the design |

The rules run in fixed steps of 1/60 s. Drawing blends the last two steps, so motion stays smooth at every frame rate.

## Content

`Content/GameData.toml` is the startup data of the project: it names each sprite and the font by asset id. The sprites are original. The font is JetBrains Mono Bold, under the SIL Open Font License (`Content/Fonts/JetBrainsMono-OFL.txt`). Guide [4. Adding Content](../../Engine/Docs/Guides/04-AddingContent.md) shows how assets work.

# Playground

Playground is a small 3D game. You walk through a valley, find six coins, and then step on the pad in the middle. Each coin is behind a different 3D feature of `moon`, so the game is also the place to try those features. A rocket stands beside the start: fly it to space, and back. It is the sample game of `moon`.

![The player beside the rocket, with the stairs, the pad, the store and the hut behind them](Docs/Images/Play.png)

## Run it

```bat
Engine\Build.bat --project Projects\Playground --run
```

You can also open **Playground** in the Launcher.

## Controls

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Walk, or drive the cart | `W`, `A`, `S` and `D`, or the arrow keys | Left stick |
| Look | Mouse | Right stick |
| Run | Hold `Left Shift` | Hold the left stick in |
| Jump | `Space` | `South` (A) |
| Get in the cart or the rocket, and out | `E` | `West` (X) |
| Fly the rocket up | Hold `Space` | Right trigger |
| Fly the rocket down | Hold `Left Shift` | Left trigger |
| Fly the rocket to the sides | `W`, `A`, `S` and `D` | Left stick |
| Let the rocket fly home and land | `R` | `North` (Y) |
| Play again after the finish | `Enter` | `Start` |
| Quit | `Escape` | `Back` |
| Developer panels | `F1` | |
| Console | `` ` `` | |

Shipping builds do not have the developer panels or the console.

## How to play

1. Find the six coins. A text tells you what to do when you come near a place.
2. Step on the pad in the middle. It turns green when you have all the coins.

| Coin | How to get it |
| --- | --- |
| Stairs | Walk up the stairs and let the orange platform carry you |
| Store | Push the crate onto the red plate. It holds the door open |
| Hut | Walk against the door to push it open |
| Cellar | Go down the ramp into the ground |
| Hill | Follow the path to the top |
| Track | Drive the cart through the blue coin |

### Fly to space

1. Walk to the rocket and press `E`.
2. Hold `Space`. The rocket is faster the higher it is, so space is 45 seconds away. It begins at 100 km, where the sky is black.
3. Press `R`. The rocket flies back to its pad by itself. Any other key gives you the controls again.

The rocket hovers when you press nothing. You can get out when it stands.

## What it shows

| Feature | Where to look |
| --- | --- |
| Character, player control and camera | The prefabs `Player` and `Camera`, which have no code of this game |
| Terrain with a material, layers and a hole | `Terrain` and `Cellar Hole` in the scene |
| Simple materials | Most parts use a material of the module `Blockout`. Some have their own **Tint** |
| Sky | `Sky`, `Clouds`, `Stars`, `Moon` and `Fog` in the scene |
| Movers | The platform, and the door of the store |
| 3D physics and joints | The crate, and the door of the hut |
| Wheels | `BCartBehavior` and the prefab `Cart` |
| A vehicle that the player gets in | `BSeatBehavior`, which the cart and the rocket share |
| A large world | The rocket, and `Origin Shift Distance` in the World Settings |
| Sensors | `BCoinBehavior`, `BPressurePlateBehavior`, `BHintBehavior` and `BGoalBehavior` |
| A subsystem that holds the rules | `SRoundSubsystem` |
| Lights | The sun, the sky light, and the lamps in the store, the hut and the cellar |
| Sounds | The coins, the finish, and the engines of the cart and the rocket |
| Input actions | `Content/Input/Playground.asset` |
| Game UI | `Content/UI` |

## Where things are

| Folder | Content |
| --- | --- |
| `Source/Playground/Private/Game` | The game class: the HUD, quit, and play again |
| `Source/Playground/Private/Round` | The round, the coins, the hints and the pad |
| `Source/Playground/Private/Doors` | The plate that opens a door |
| `Source/Playground/Private/Cart` | The cart |
| `Source/Playground/Private/Rocket` | The rocket |
| `Source/Playground/Private/Seats` | Getting in and out |
| `Source/Playground/Tests` | A test that plays the valley from the start to the finish |
| `Tests` | The picture test and the editor test |
| `Content` | The [assets](Content/README.md) |

To change the valley without code, open `Content/Scenes/Valley` in the editor.

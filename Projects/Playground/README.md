# Playground

Playground is a small 3D game. You walk through a valley, find six coins, and then step on the pad in the middle. Each coin is behind a different 3D feature of `moon`, so the game is also the place to try those features. It is the 3D sample game of `moon`.

![The player in front of the valley, with the stairs, the pad, the store and the hut](Docs/Images/Play.png)

## Run it

```sh
Engine/Build.sh --project Projects/Playground --run
```

You can also open **Playground** in the Launcher.

## Controls

| Action | Keyboard and mouse | Gamepad |
| --- | --- | --- |
| Walk, or drive the cart | `W`, `A`, `S` and `D`, or the arrow keys | Left stick |
| Look | Mouse | Right stick |
| Run | Hold `Left Shift` | Hold the left stick in |
| Jump | `Space` | `South` (A) |
| Get in the cart, and out | `E` | `West` (X) |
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

## What it shows

| Feature | Where to look |
| --- | --- |
| Character, player control and camera | The prefabs `Player` and `Camera`, which have no code of this game |
| Terrain with layers, a hole and a path | `Terrain`, `Cellar Hole` and `Hill Path` in the scene |
| Scatter | `Rocks` in the scene |
| Movers | The platform, and the door of the store |
| 3D physics and joints | The crate, and the door of the hut |
| Wheels | `MCart` and the prefab `Cart` |
| Sensors | `MCoin`, `MPressurePlate`, `MHint` and `MGoal` |
| A subsystem that holds the rules | `MRound` |
| Lights | The sun, the sky light, and the lamps in the store, the hut and the cellar |
| Sounds | The coins, the finish, and the engine of the cart |
| Input actions | `Content/Input/Playground.input` |
| Game UI | `Content/UI` |

## Where things are

| Folder | Content |
| --- | --- |
| `Source/Playground/Private/Game` | The game class: the HUD, quit, and play again |
| `Source/Playground/Private/Round` | The round, the coins, the hints and the pad |
| `Source/Playground/Private/Doors` | The plate that opens a door |
| `Source/Playground/Private/Cart` | The cart |
| `Source/Playground/Tests` | A test that plays the valley from the start to the finish |
| `Tests` | The picture test and the editor test |
| `Content` | The [assets](Content/README.md) |

To change the valley without code, open `Content/Scenes/Valley/Valley.scene` in the editor.

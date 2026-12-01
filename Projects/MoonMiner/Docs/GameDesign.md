# Moon Miner: one-page design

**Pitch:** a small mining ship drifts around a field of moon rocks. Mine ore, dodge debris, and bring the ore home before the oxygen runs out. One run lasts at most three minutes; the score is the ore that you bank.

**Purpose for the engine:** the first game of roadmap step 1. It needs sprites, text, a camera that follows the player, circle collision, game states, and content that is referenced by asset id. Since roadmap step 4, its ship, rocks and debris move on the engine's 2D physics, which bounces the ship off rocks and walls and finds the debris hits. It also plays sounds: the engine and the laser as loops, and a blip, a chime, a hit and a bump for ore, banking, debris and collisions.

## Player experience

Each run is a loop of greed and safety. Ore far from the base is richer, but the trip back costs oxygen. The player decides, again and again, "one more rock, or go home now?"

## Controls

| Key | Action |
| --- | --- |
| W or Up | Thrust forward |
| A / D or Left / Right | Turn |
| S or Down | Brake |
| Space (held) | Mine the ore rock in range |
| Enter | Start, or play again |
| Escape | Quit |

## Rules

- **Ship:** turns and thrusts with inertia, so it drifts. Drag slowly stops it.
- **Ore rocks:** drift slowly. Hold Space within mining range to take one ore at a time. A rock disappears when it has no ore left. Rocks farther from the base hold more ore.
- **Debris:** small, fast pieces that cross the field. A hit costs oxygen and pushes the ship away.
- **Oxygen:** goes down all the time. Thrust uses a little more.
- **Base:** at the center of the world. Inside the base ring, oxygen refills and the carried ore is banked.
- **End of a run:** oxygen reaches zero (carried ore is lost), or the three minutes are over (carried ore is lost too, only banked ore counts).
- **Score:** banked ore × 10.

## States

```text
Title ──Enter──► Playing ──oxygen 0 or time up──► Game Over ──Enter──► Playing
```

## Screen

- The camera follows the ship. The world is larger than the screen.
- HUD: oxygen bar, carried ore, score, time left, and an arrow at the screen edge that points to the base when it is off screen.

## Tuning (first values)

| Value | Amount |
| --- | --- |
| World size | 8000 × 8000 cm, base at the center |
| Ship thrust | 900 cm/s² |
| Ship turn rate | 220 degrees/s |
| Ship drag | 0.6 per second |
| Ship top speed | 900 cm/s |
| Mining range | 160 cm from the rock edge |
| Mining rate | 1 ore every 0.35 s |
| Oxygen | 100, −2.5 per second, −1.5 more per second while thrusting |
| Debris hit | −12 oxygen |
| Run length | 180 s |
| Base ring radius | 350 cm |

The tuning values are named constants in the game code until reflection exists. Then they move into authored data.

## Content

All art is original and simple: a ship, three rock sizes, an ore crystal, debris, and the base. The font is JetBrains Mono (SIL Open Font License). The game's data file names each sprite and the font by asset id.

## Out of scope

Sound, menus beyond the title, saving high scores, controller input, and physics simulation beyond circles.

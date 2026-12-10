# Moon Miner: game design

You have a small ship, a field of moon rocks, and not much oxygen. Rocks far from the base hold more ore, but the trip back uses oxygen. After each rock you decide: one more, or go home?

## Rules

- **Goal:** bring as much ore as you can to the base. Each ore gives 10 points.
- **Ship:** it continues to move when you stop the engine, and becomes slower over time. It bounces off rocks and off the edge of the field.
- **Rocks:** they move slowly. The laser takes ore from the nearest rock in range. A rock with no ore disappears.
- **Debris:** it moves fast. A hit takes oxygen and pushes the ship away.
- **Oxygen:** it goes down all the time, and faster while the engine is on.
- **Base:** it is at the center of the field. Inside its ring, oxygen goes up and the base takes the ore from your ship.
- **End:** a run ends when the oxygen or the time is at 0. Ore that is still in the ship is lost.

## Screens

| Screen | Shows | Next |
| --- | --- | --- |
| Title | The field, behind the menu | `Enter` starts a run |
| Run | Oxygen, ore, score, time, and an arrow to the base | The end of the oxygen or the time |
| Game over | The score | `Enter` starts a new run |

## Values

You find the values of the field and the rules in World Settings, below **Mining Run**. The values of the ship and the rocks are on their prefabs.

### Run

| Value | Amount |
| --- | --- |
| Time | 180 s |
| Points for each ore | 10 |
| Oxygen at the start | 100 |
| Oxygen use | 2.5 per second |
| Added use while the engine is on | 1.5 per second |
| Oxygen gain in the base | 30 per second |
| Radius of the base | 350 cm |

### Ship

| Value | Amount |
| --- | --- |
| Thrust | 900 cm/s² |
| Brake | 1200 cm/s² |
| Top speed | 900 cm/s |
| Turn rate | 220 degrees per second |
| Drag without thrust | 0.6 per second |
| Laser range | 160 cm from the edge of the rock |
| Laser speed | 1 ore in 0.35 s |

### Field

| Value | Amount |
| --- | --- |
| Size | 8000 × 8000 cm |
| Rocks | 40 |
| Debris | 10 |
| Distance between the base and the nearest rock | 900 cm or more |
| Rock speed | 0 to 25 cm/s |
| Debris speed | 300 to 550 cm/s |
| Debris hit | 12 oxygen lost, and a push of 450 cm/s |
| Time between hits | 1 s or more |

| Rock | Radius | Ore near the base | Ore at the edge of the field |
| --- | --- | --- | --- |
| Small | 45 cm | 2 | 6 |
| Medium | 75 cm | 4 | 12 |
| Large | 105 cm | 6 | 18 |

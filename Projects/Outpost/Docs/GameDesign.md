# Outpost: game design

You drive a rover at a base on the Moon and push the cargo crates into the hangar, as fast as you can. The low gravity makes the rover slide and roll far, so you must drive with care.

## Rules

- **Goal:** push the 8 cargo crates into the hangar bay. Four are near the airlock, and four are near the landing pad.
- **Delivery:** a crate counts when it goes into the bay. It becomes green, and counts one time only.
- **Stock:** the crates that are in the hangar at the start do not count.
- **Clock:** it starts with the game and stops after the last crate.
- **Rover:** the front and rear wheels steer in opposite directions, so it turns in a small space. It steers less at high speed.
- **Reset:** the rover stands up again on its wheels, where it is. If it falls out of the world, it goes back to its start.
- **Obstacles:** the buildings, the tanks, the lander and the boulders do not move. The small rocks do not touch the rover.

## Screen

| Part | Shows |
| --- | --- |
| Compass | The direction of the base and the bay |
| Marker | The position of the bay |
| Text | The speed, the distance to the base, the number of crates, and the time |
| Controls | The keys, for the first 20 seconds |

Photo mode removes all of these.

## Values

### Rover

The values are on the **Rover** prefab.

| Value | Amount |
| --- | --- |
| Mass | Approximately 700 kg: the body 486 kg, and six wheels of 35 kg |
| Top speed | 500 cm/s forward, 200 cm/s in reverse |
| Motor torque | 60 N·m for each wheel |
| Brake torque | 90 N·m for each wheel |
| Handbrake torque | 250 N·m for each wheel |
| Rolling torque without throttle | 3 N·m for each wheel |
| Steering angle | 28° when it stands still, 35% of that at top speed |
| Steering speed | 90° per second |
| Wheel radius | 41 cm |
| Suspension | 1.6 Hz, damping 0.35, travel 16 cm |

### Cargo and bay

| Value | Amount |
| --- | --- |
| Crate size | 101 × 108 × 101 cm |
| Crate mass in the scene | Approximately 200 kg |
| Crate mass from `-Crates` | Approximately 130 kg |
| Bay size | 11 × 9.5 × 3 m |

### Camera

The values are on the **Chase Camera** prefab.

| Value | Amount |
| --- | --- |
| Distance behind the rover | 9.5 m |
| Height | 3.8 m |
| Speed that it follows with | 5 per second |
| Speed in photo mode | 9 m/s, and 5 times more with `Left Shift` |
| Turn speed in photo mode | 80° per second |

### World

| Value | Amount |
| --- | --- |
| Gravity | 1.62 m/s², as on the Moon. Set it in World Settings |
| Time that the controls show | 20 s. Set it in `Content/Settings/Outpost.toml` |

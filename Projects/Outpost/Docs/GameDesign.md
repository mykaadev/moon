# Outpost: one-page design

**Pitch:** a six-wheeled rover at a lunar base at dawn. Drive it around the base, and push the cargo crates that lie about into the hangar bay. The clock runs until the last crate is in.

**Purpose for the engine:** the 3D showcase. It needs meshes, physical light, a height-field terrain, 3D physics with wheel joints, a camera that follows the player without passing through the ground, input on keyboard and gamepad, a HUD in the engine's UI widgets, prefabs, and a scene made by a level designer that the game code does not hard-code.

## Player experience

Driving should feel like the Moon: the rover is heavy but light on its feet. It rolls on long after the throttle is off, floats over bumps, drifts in hard turns, and takes a while to stop. Pushing a crate is a small puzzle: a crate tumbles if it is hit too fast, and slides off the nose in a turn.

## Controls

| Keyboard | Gamepad | Action |
| --- | --- | --- |
| W / S or Up / Down | right / left trigger | drive; brake, then reverse |
| A / D or Left / Right | left stick | steer |
| Space | East (B) | handbrake |
| R | North (Y) | put the rover back on its wheels |
| P | Start | photo mode on and off |
| W A S D, Q / E, arrows, Left Shift | sticks, shoulders, right trigger | photo mode: fly, down / up, look, faster |
| Escape | Back | quit |

## Rules

- **Rover:** six wheels on suspension, each with its own motor. The front and rear pairs steer, the rear ones the other way, so it turns tightly. In a turn each motor runs at the speed of its own wheel's arc, so the wheels do not fight the turn. Steering narrows at speed. Throttle back while rolling forward brakes; once nearly stopped, it reverses.
- **Cargo:** the crates of the scene's stacks, at the airlock and at the pad. A crate counts as delivered the moment it enters the hangar bay; it turns green and counts once. The stack already in the hangar is stock, not cargo.
- **Props:** crates are loose and can be pushed and toppled. Buildings, fuel tanks in their racks, the lander, the landing pad and the boulders are solid. The small rocks are only for the eye: the rover drives through them.
- **Clock:** runs from the start until the last crate is in, then stops and shows the time.
- **Falling off:** a rover that falls out of the world goes back to its start. A rover on its side or roof is put back on its wheels with Reset.

## Screen

- The camera follows behind the rover, swings round to its heading, and pulls in rather than pass through the ground or a building.
- HUD: speed, distance to the base, a compass strip with the base and the bay marked, a marker over the bay, the cargo count and the clock, and the controls for the first seconds.
- Photo mode hides the HUD.

## Tuning (first values)

| Value | Amount |
| --- | --- |
| Gravity | 1.62 m/s² (the Moon's), from the scene's World Settings |
| Rover mass | about 700 kg: body 486 kg, six wheels of 35 kg |
| Wheel | radius 41 cm, suspension 1.6 Hz with damping 0.35 and 16 cm of travel |
| Top speed | 500 cm/s (18 km/h); reverse 200 cm/s |
| Acceleration | 0 to top speed in about 3.5 s: the Moon's grip, 1.62 m/s² times a friction of 1, is the limit |
| Motor torque | 60 N·m a wheel; brakes 90 N·m, handbrake 250 N·m, rolling 3 N·m |
| Steering | 28° at a standstill, down to 35 % of that at top speed, turning at 90°/s |
| Crate | 101 × 108 × 101 cm; about 200 kg in the scene's stacks, 130 kg from `-Crates` |
| Chase camera | 9.5 m behind, 3.8 m up, follows at 5 per second |
| Photo mode | 9 m/s, 5 times that with Fast; turns at 80°/s |
| Hangar bay | 11 × 9.5 m, inside the hangar from its back wall |
| Autopilot | 85 % throttle on straights; within 12 m of a corner sharper than 60° it brakes to 150 cm/s, as a faster rover slides wide |

The rover's and the camera's numbers are on their behaviors in the prefabs; the setup's numbers are in the game settings (`Content/Settings/Outpost.toml`), and the crates' on the Crate Stack prefab.

## Out of scope

Sound, menus, saving a best time, damage, fuel, and more jobs than one.

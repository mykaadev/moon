# Gameplay Parts

The engine has ready-made parts for 3D games. Each part is a behavior: you add it to an entity, change its values in **Details**, and select **Play**. You do not write code. When you want more, your code calls the functions of the part.

## Use the parts in your game

Add the module to the `CMakeLists.txt` of your game module:

```cmake
engine_module(MyGame
    PUBLIC_DEPS Core World Gameplay
)
```

Build the game and open the editor. The parts are then in the **Add** menu of **Details**.

## Character

A character walks, runs, jumps and falls. It slides along walls, walks up steps and slopes, rides on lifts and pushes crates.

### Make a character

1. Make an entity where the feet of the character must be.
2. Add a **Collider 3D**. Set **Shape** to `Capsule`, **Radius** to `35`, **Height** to `180` and **Offset** to `(0, 0, 90)`.
3. Add a **Body 3D**. Set **Type** to `Kinematic` and **Gravity Scale** to `2`.
4. Add a **Character**.
5. For its picture, make a child entity with a **Static Mesh**.

### Control it from code

Get the character of an entity, and tell it what to do:

```cpp
MCharacter& Guard = *GetEntity().FindBehavior<MCharacter>();
Guard.Move(ToPlayer.GetSafeNormal());    // Until the next call
Guard.SetRunning(true);
Guard.Jump();
```

| Function | What it does |
| --- | --- |
| `Move(Direction)` | Goes in a direction until the next call. A direction of length 1 is the full speed, and zero stops |
| `SetRunning(bRunning)` | Runs, or walks |
| `Jump()` | Jumps, also when it lands a moment later |
| `Launch(Velocity)` | Throws it, such as from a spring |
| `Teleport(Location)` | Puts its feet at a place at once, and stops it |
| `IsOnGround()`, `GetGround()` | Tell you if it stands, and on which entity |
| `GetVelocity()` | Tells you how fast it goes, without the movement of a lift under it |

To do something when it jumps or lands, bind its events in `OnSetup`:

```cpp
void MFootsteps::OnSetup()
{
    FindBehavior<MCharacter>()->OnLanded.Add(this, &MFootsteps::PlayLanding);
}

void MFootsteps::PlayLanding(float FallSpeed)
{
    // FallSpeed is in centimeters per second
}
```

### Properties

| Property | Default | Meaning |
| --- | --- | --- |
| `WalkSpeed`, `RunSpeed` | `350`, `650` | The speeds, in centimeters per second |
| `Acceleration` | `4000` | How quickly it changes its speed on the ground |
| `AirAcceleration` | `1200` | How quickly it changes its speed in the air. `0` gives no control there |
| `TurnRate` | `720` | How fast it turns to where it goes, in degrees per second |
| `JumpHeight` | `130` | The height of a jump, in centimeters, at any gravity |
| `JumpForgiveness` | `0.1` | A jump this many seconds after a ledge, or before landing, still counts |
| `StepHeight` | `40` | The tallest step that it walks up, in centimeters |
| `MaxSlope` | `46` | The steepest slope that it stands on, in degrees |
| `PushForce` | `100000` | How hard it pushes. The default moves a crate of up to about 150 kg |

The size of the character is the capsule of its **Collider 3D**. **Gravity Scale** of its **Body 3D** tells how fast it falls: a larger number gives a shorter jump of the same height.

### Limits

- Without a capsule and a kinematic body, the character gives one warning and stays still.
- A door or a lift that moves into it pushes it aside. When there is no space, the two overlap and nothing hurts the character. Damage is for your game.
- It does not climb or hang from a ledge.
- The engine does not play animations of characters.

## Player Control

A player control lets the player drive the **Character** on the same entity. Forward is where the camera looks.

### Let the player control a character

1. Add a **Player Control** to the entity of the character. It has no properties.
2. Give your project an [input file](Input.md#add-an-action) with a context named `Play` and these actions:

| Action | Type | What it does |
| --- | --- | --- |
| `Move` | `Axis2D` | Walks |
| `Run` | `Bool` | Runs while the player holds it. You can leave it out |
| `Jump` | `Bool` | Jumps. Use the trigger `Pressed`. You can leave it out |
| `Look` | `Delta2D` | Turns the [follow camera](#follow-camera), in degrees |

The player control turns the context on and off, so your code does not do it.

### Stop the controls while a menu is open

Turn the player control off. The character stops, and the camera lets go of the mouse:

```cpp
if (MPlayerControl* const Player = MPlayerControl::FindPlayer(GetWorld()))
{
    Player->SetEnabled(false);
}
```

Keep the pointer, and turn the same player control on again when the menu closes. `FindPlayer` finds only a control that is on.

### Change to another character

Turn off the player control of the first character, and turn on the one of the second character. The order does not matter. The follow camera goes to the second character.

### Limits

- There is one player. When two player controls are on, the same keys drive both characters.

## Follow Camera

A follow camera stays behind the player, as in a third-person game. The player turns it with the mouse or a stick. It stays on the near side of walls.

### Make a follow camera

1. Make an entity with a **Camera**.
2. Set **Projection** to `Perspective`, and **Priority** to `1`, so that it wins over the other cameras of the scene.
3. Add a **Follow Camera**.

It finds the player by itself. To follow another entity, set **Target**.

The player turns the camera with the action `Look` in the context `Play`. The camera holds the mouse while a [Player Control](#player-control) is on.

### Properties

| Property | Default | Meaning |
| --- | --- | --- |
| `Target` | empty | The entity that it follows. Empty follows the player |
| `Distance` | `450` | How far behind it stays, in centimeters |
| `Height` | `150` | The point that it turns around, in centimeters above the feet of the target. Keep this point inside the collider of the target |
| `PitchRange` | `-75` to `60` | The lowest and the highest angle that it looks at, in degrees |
| `FollowRate` | `18` | How fast it catches up with the target. A larger number is stiffer. `0` does not lag |
| `CollisionRadius` | `20` | The size of the ball that keeps it out of walls, in centimeters |
| `PassedLayer` | empty | A [collider layer](Physics3D.md) that it looks through, such as the layer of your crates |

### Control it from code

```cpp
MFollowCamera& Follow = *Camera.FindBehavior<MFollowCamera>();
Follow.Follow(Boss);          // Until you call it with an empty entity
Follow.Look(90.0f, -10.0f);   // Degrees about up, and above level
```

When the target jumps to a place far away, the camera jumps too.

## Source

| Type | Responsibility |
| --- | --- |
| `MCharacter` | Moves an entity as a character |
| `MPlayerControl` | Gives the input of the player to the character |
| `MFollowCamera` | Keeps a camera behind the player |

The module is in `Engine/Source/Engine/Gameplay`.

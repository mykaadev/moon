# Input

Gameplay code reads **actions**, such as Thrust or Move, never keys. An `.input` file in the project's content says which keys, mouse buttons and gamepad inputs drive each action, so controls change in data. `MInput` (`Input/MInput.h`) evaluates the actions once a frame; `Application.GetInput()` returns it. [Guide 10](../Guides/10-InputActions.md) walks through it.

```cpp
// Once, in OnStart
Thrust = Input.FindAction("Thrust");
Turn = Input.FindAction("Turn");
Input.ActivateContext("Flight");

// Each step
if (Input.IsActionActive(Thrust)) { ... }
const float Steer = Input.GetAxis(Turn);
```

## How it works

Between the devices and the game sits a layer of **actions**, filled from data:

```
Keyboard.Space ──────────────┐
Mouse.Left ──────────────────┼──▶ Mine (Bool)    ──▶ if (Input.IsActionActive(Mine)) ...
Keyboard.F, held 0.2 s ──────┘
Keyboard.A ──────────────────┐
Keyboard.D, negated ─────────┼──▶ Turn (Axis1D)  ──▶ Input.GetAxis(Turn): -1..1
Gamepad.LeftStickX, negated ─┘
            ▲
   the bindings of the active contexts, from the .input file
```

Bindings are grouped in **contexts**, such as Flight and Menu, which the game switches on and off: in the menu, the Menu context reads the arrow keys; in flight, the Flight context reads them as steering. A context with a higher priority reads first and can **consume** its inputs, so a context below it does not see them.

| Gives | Because |
| --- | --- |
| **Controls in data** | changing a key, adding a gamepad, or offering a second layout edits the `.input` file, not the game's code |
| **One code path for every device** | the game reads Thrust the same way whether it came from a key or a trigger |
| **Modes that do not fight** | contexts keep menu keys and flight keys apart, and priorities settle which one wins |

| Costs | So |
| --- | --- |
| **One frame's resolution** | actions are read once a frame. `WasActionPressed` is true for one frame, and a frame can hold zero fixed steps or several, so read presses in `OnUpdate` and held values (`IsActionActive`, `GetAxis`) in `OnFixedUpdate` |
| **Names must match** | the game finds actions by the names in the file; a renamed action is not found until the code changes too |
| **Contexts start off** | an action reads nothing until the game activates a context that binds it |

## The parts

| Part | Header | Is |
| --- | --- | --- |
| `MInput` | `Input/MInput.h` | the devices of this frame and the actions; owned by the application |
| `FInputActionSet` | `Input/Data/FInputActionSet.h` | the contents of an `.input` file, as data: contexts, actions, bindings |
| `FInputActionFile` | `Input/Library/FInputActionFile.h` | reads an `.input` file into an `FInputActionSet` |
| `MInputActions` | `Input/MInputActions.h` | the evaluation of actions from device states; `MInput` holds one |
| `FInputSource` | `Input/FInputSource.h` | one input of one device, such as `Keyboard.W` |
| `FInputDeviceState` | `Input/Data/FInputDeviceState.h` | the state of every device in one frame |
| `EKey`, `EMouseButton`, `EGamepadInput`, `EInputDevice`, `EInputTrigger`, `FInputActionId`, `FInputActionEvent`, ... | `Input/InputTypes.h` | the small types of input |

## Devices

| Device | Inputs | Name in files |
| --- | --- | --- |
| Keyboard | physical key positions, named after a US keyboard: `A`–`Z`, `Num0`–`Num9`, `F1`–`F12`, `Escape`, `Enter`, `Space`, `Tab`, `Backspace`, `Grave`, `Left`, `Right`, `Up`, `Down`, `LeftShift`, `RightShift`, `LeftControl`, `RightControl`, `LeftAlt`, `RightAlt` | `Keyboard.W` |
| Mouse | `Left`, `Right`, `Middle`, `Back`, `Forward` | `Mouse.Left` |
| Gamepad | buttons by position: `South`, `East`, `West`, `North`, `Back`, `Guide`, `Start`, `LeftStickButton`, `RightStickButton`, `LeftShoulder`, `RightShoulder`, `DPadUp`, `DPadDown`, `DPadLeft`, `DPadRight`; axes: `LeftStickX`, `LeftStickY`, `RightStickX`, `RightStickY` (−1 to 1, up and right positive), `LeftTrigger`, `RightTrigger` (0 to 1); sticks as 2D: `LeftStick`, `RightStick` | `Gamepad.South` |

- Gamepad buttons are named by position, so `South` is A on an Xbox pad and Cross on a PlayStation pad.
- The first gamepad connected is used; when it is disconnected, another connected one takes over. The log says which.
- Keys and clicks that go into a tool panel or a text field do not reach the game.

## The `.input` file

An `.input` file is TOML, an asset of type `InputActions` in `Content/`, with a `.meta` file like any other asset:

```toml
[Contexts.Flight]
Priority = 5
Description = "While a run is on"

[Contexts.Flight.Actions.Turn]
Type = "Axis1D"
Description = "Turn the ship: positive turns left"
Bindings = [
    { Input = "Keyboard.A" },
    { Input = "Keyboard.D", Negate = true },
    { Input = "Gamepad.LeftStickX", Negate = true, DeadZone = 0.2 },
]

[Contexts.Flight.Actions.Mine]
Bindings = [
    { Input = "Keyboard.Space" },
    { Input = "Mouse.Left" },
    { Input = "Keyboard.F", Trigger = "Hold", HoldSeconds = 0.2 },
]
```

| Context key | Meaning |
| --- | --- |
| `Priority` | contexts with a higher priority read their inputs first, and can consume them; 0 when left out |
| `Description` | when the context is active, for people |

| Action key | Meaning |
| --- | --- |
| `Type` | `Bool` (on or off), `Axis1D` (−1 to 1) or `Axis2D` (a direction no longer than 1; X is right, Y is forward); `Bool` when left out |
| `Consume` | `true` to hide this action's inputs from contexts of lower priority while this context is active |
| `Description` | what the action does |
| `Bindings` | the inputs that drive it |

| Binding key | Meaning |
| --- | --- |
| `Input` | the input, such as `Keyboard.W`; needed |
| `Trigger` | `Held` (while down, the default), `Pressed` (the frame it goes down), `Released` (the frame it goes up) or `Hold` (while down, after `HoldSeconds`) |
| `HoldSeconds` | for `Hold`: how long the input must be down, in seconds |
| `Negate` | `true` flips the value, such as for the key that turns the other way |
| `Axis` | for a one-axis input in an `Axis2D` action: `X` (right, the default) or `Y` (forward) |
| `DeadZone` | for sticks and triggers: values nearer to 0 than this count as 0, and the rest is spread over the whole range, so the value still reaches 1 |

The same action name in two contexts is one action; its type must agree. Unknown keys, unknown inputs, a 2D stick in a one-axis action and a `Hold` without `HoldSeconds` are refused with the file and the place.

## How actions get their values

Once a frame, after the platform events and before the game's update, the actions are evaluated:

1. Active contexts read their bindings, highest priority first; of two with the same priority, the one activated later reads first.
2. A binding reads its input, applies its dead zone, and fires as its trigger says. An input counts as down at half its range or more.
3. A firing binding adds its value: a held stick or trigger its amount, a key or a press or release 1; `Negate` flips it, and `Axis` places it in a 2D action.
4. `Bool` actions are on when any binding fires. `Axis1D` values are clamped to −1..1, so two opposite keys cancel out. `Axis2D` values are shortened to length 1.
5. After a context's consuming actions are read, their inputs read as up for every context of lower priority.

Holds count real time, so a half-second hold takes half a second at any `p.TimeScale`.

## Reading actions

| `MInput` call | Gives |
| --- | --- |
| `FindAction(Name)` | an `FInputActionId`; invalid when there is no such action. Find once, such as in `OnStart`, and keep it |
| `IsActionActive(Action)` | true while the action fires |
| `WasActionPressed(Action)`, `WasActionReleased(Action)` | true in the frame it starts or stops firing |
| `GetAxis(Action)` | the value of an `Axis1D` action; 1 or 0 for a `Bool` action |
| `GetAxis2D(Action)` | the value of an `Axis2D` action |
| `ActivateContext(Name)`, `DeactivateContext(Name)`, `IsContextActive(Name)` | which contexts are read |
| `AddActions(Set)` | adds the contexts and actions of a parsed file |
| `IsKeyDown(Key)`, `WasKeyPressed(Key)`, `WasKeyReleased(Key)`, `IsMouseButtonDown(Button)`, `WasMouseButtonPressed(Button)` | raw devices, for tools and quick tests |
| `GetDevices()`, `GetGamepadName()`, `GetActions()` | the state of every device and action, for tools |
| `SetActionsMuted(bMuted)`, `AreActionsMuted()` | mutes every action, as if no key were held, while the raw devices still read for tools; the editor mutes them while it simulates or has ejected from the game |

`Application.AddInputActions(Id)` loads an `.input` asset and adds it in one call; `MAssetManager::LoadInputActions(Id)` only loads it. Contexts start off: the game activates the ones it needs.

Actions change once a frame. Like `WasKeyPressed`, `WasActionPressed` is meant for `OnUpdate`; `OnFixedUpdate` reads held values, such as `IsActionActive` and `GetAxis`.

## The Input panel

The developer overlay's **Input** panel (`Debug.Input`) shows the gamepad in use, every context with a box to turn it on or off, each two-axis action as a round pad with a dot at its value, every other action as a lamp (idle, triggered, or "context off" while no context that maps it is active; its bindings show as a tooltip), and what happened recently, newest first: "Keyboard.W → Move" when an action starts, "Move ended", and "Keyboard.Space → Dash (blocked: Menu consumes it)" when a context of higher priority consumed the input.

`Input.ClearActions()` removes every context and action, so the same file can be added again; the [editor](Editor.md#two-worlds) clears them when a game it plays stops.

Tools read the same events from `MInputActions::GetEvents()`: each `FInputActionEvent` has the action, the change (`Started`, `Ended` or `Blocked`), the input, and the context that blocked it.

## What comes next

The editor's input actions window (step 6), as designed on the [canvas](../Design/UI/README.md), with a live test; players rebinding controls and keeping their bindings; more than one gamepad for local multiplayer.

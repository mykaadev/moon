# Input

Games read **actions**, not keys. An action is something the player does, such as Thrust or Jump; an `.input` file binds it to keys, mouse buttons and gamepad inputs. Actions live in **contexts**, such as Menu or Flight, which the game turns on and off. Players can change the bindings without touching the code.

```
MoonMiner.input
├─ Game     (priority 0, always on)       Quit
├─ Flight   (priority 5, during a run)    Turn · Thrust · Brake · Mine
└─ Menu     (priority 10, on menus)       Start · MenuUp · MenuDown
```

## An .input file

```toml
[Contexts.Flight]
Priority = 5
Description = "While a run is on"

[Contexts.Flight.Actions.Turn]
Type = "Axis1D"
Description = "Turn the ship: positive turns left"
Bindings = [
    { Input = "Keyboard.A" },
    { Input = "Keyboard.D", bNegate = true },
    { Input = "Gamepad.LeftStickX", bNegate = true, DeadZone = 0.2 },
]

[Contexts.Flight.Actions.Mine]
Bindings = [
    { Input = "Keyboard.Space" },
    { Input = "Mouse.Left" },
    { Input = "Keyboard.F", Trigger = "Hold", HoldSeconds = 0.2 },
]
```

| Part | Values |
| --- | --- |
| action `Type` | `Bool` (the default), `Axis1D` (−1 to 1), `Axis2D` (a direction; bind each one-axis input with `Axis = "X"` or `"Y"`) |
| `Input` | `Keyboard.<Key>`, `Mouse.Left`/`Right`/`Middle`/`Back`/`Forward`, `Gamepad.<Input>` |
| `Trigger` | `Held` (the default), `Pressed`, `Released`, `Hold` (after `HoldSeconds`) |
| `bNegate`, `DeadZone` | flip the value; ignore small stick and trigger movement |
| context `Priority` | higher contexts read inputs first; an action with `bConsume = true` hides its inputs from lower ones |

Contexts, actions and bindings are reflected structs, so the keys are their fields and a table's name is the context's or action's name. A key of the wrong kind is an error, as an unknown key is: `Priority = 2.0`, `bNegate = 1`, `Trigger = 9` or `[Contexts] Gameplay = 5` stops the file with its place. Names of types, triggers and inputs are read in any letter case, and the old keys `Negate` and `Consume` still read.

Gamepad inputs are named by position, so `Gamepad.South` is A on an Xbox pad and Cross on a PlayStation pad. The sticks are `LeftStickX`, `LeftStickY`, `RightStickX`, `RightStickY`, or `LeftStick` and `RightStick` for both axes; the triggers are `LeftTrigger` and `RightTrigger`.

## Reading actions in a behavior

The input is a session subsystem, so every world finds it. Find the actions once, then read them each step:

```cpp
void MShipController::OnSetup()
{
    Input = GetWorld().GetSubsystem<MInput>();
    TurnAction = Input->FindAction("Turn");
    MineAction = Input->FindAction("Mine");
}

void MShipController::OnFixedUpdate(float FixedDeltaTime)
{
    const float Turn = Input->GetAxis(TurnAction);
    const bool bMine = Input->IsActionActive(MineAction);
    ...
}
```

| Call | True or gives |
| --- | --- |
| `IsActionActive` | while the action fires |
| `WasActionPressed`, `WasActionReleased` | in the frame it starts or stops |
| `GetAxis`, `GetAxis2D` | its value |
| `IsKeyDown`, `WasKeyPressed` | a raw key, for tools and quick tests |

## Setting it up

The game loads its `.input` asset and turns contexts on:

```cpp
Application.AddInputActions(View.InputActions);   // an .input asset id
static constexpr FStringView Needed[] = {"Quit", "Turn", "Mine"};
if (TResult<void> Found = Input.RequireActions(Needed); Found.IsError())
{
    return Found.GetError();                      // "The input actions have no 'Mine'. ..."
}
Input.ActivateContext("Game");
Input.ActivateContext("Flight");                  // when a run starts
Input.DeactivateContext("Menu");
```

`AddInputActions` hands the asset to `MInput::AddActions(Registry, Id)`, which reads it with `FInputActionFile::Load`; tools can call either. An action whose contexts are all off never fires. While the editor shows the game without giving it the controls, actions are muted.

## Key hints

Show the player's real bindings instead of writing them into texts. `MInput::GetActionKeys(Action)` gives text such as `W / Up`, or the gamepad inputs while a gamepad is connected. In a game UI screen, `FWidgetKeys::Add(Bindings, Input)` fills `{Keys.<Action>}`, so a widget's text can be `"{Keys.Mine} to mine"` ([Game UI](GameUI.md)).

## A free camera

The engine's **Free Camera** behavior flies a camera from fixed action names that the game's `.input` file declares, in a `FreeCamera` context, with the keys it likes:

| Action | Type | Does |
| --- | --- | --- |
| `FreeCameraMove` | Axis2D | flies along the ground: X right, Y forward |
| `FreeCameraLift` | Axis1D | flies straight up or down |
| `FreeCameraLook` | Axis2D | turns: X right, Y up |
| `FreeCameraFast` | Bool | held, flies faster |

The context is on while the viewed camera's Free Camera runs. Without those actions the camera stays still and a warning says what is missing ([3D rendering](Rendering3D.md)).

## Holding the mouse

For mouse look, ask to hold the mouse in every frame you need it, and read how far it moved:

```cpp
// In OnUpdate, which runs every frame; OnFixedUpdate skips frames, and each skipped one lets go
MInput& Input = *GetWorld().GetSubsystem<MInput>();
Input.CaptureMouse();                          // every frame; a frame without it lets go
const FVector2 Turn = Input.GetMouseMotion();  // this frame's motion, X right, Y down
```

The mouse is held from the frame after the request: the cursor hides and stays where it is, and only the motion reads. It goes back where it was when the requests stop, or when the window loses focus. The motion is in window pixels with the system's mouse speed applied, so a held mouse moves as far as the free cursor would; some platforms give raw device counts instead. Mouse motion is not yet an action input.

## Trying it

Open the **Input Monitor** panel from **Window › Debug** in Debug and Development builds, or start the game with `-ShowPanels=Debug.Input`. It lists every context and action with its value and bindings, live, while you press things. A context or action you don't see there is not loaded.

## How it works inside

### A frame of input

```
frame
├─ BeginFrame       last frame's devices kept as Previous; mouse motion back to 0; last frame's CaptureMouse takes effect
├─ PumpEvents       the window hands each platform event to its listeners, the UI and then the input: keys and buttons set or cleared, motion added up, gamepads plugged in or out; then the window holds the mouse while the input does; a close request goes back to the application
├─ UpdateActions    the gamepad read; every action worked out once, with the frame's real time
└─ fixed steps, update, drawing: behaviors read the actions as they are now
```

The devices are an `FInputDeviceState`: a down flag per key, mouse button and gamepad button, and a value per gamepad axis (sticks from −1 to 1 with up and right positive, triggers from 0 to 1). Keys and buttons come from the window's events; key repeats are ignored. The gamepad is read directly once a frame. Only the first connected gamepad is used; when it is unplugged, another connected one takes over.

While the tool UI holds the keyboard or the mouse, presses go to it and not to the game. Releases always reach the game, so no key sticks down, and the developer and console keys always reach it. When the window loses focus every key and button is released.

### Working out the actions

`MInputActions::Update` starts each action at rest, then walks the active contexts from the highest `Priority` down. Of two contexts with the same priority, the one turned on last goes first. For each binding of each action:

1. An input that a binding above consumed reads as released.
2. The `DeadZone` cuts small values, and what is left is stretched so the value still reaches 1.
3. The input is **down** when its value (or a stick's length) is at least 0.5. The `Trigger` decides whether the binding fires: `Held` while down, `Pressed` on the frame it goes down, `Released` on the frame it goes up, `Hold` once it has been down `HoldSeconds` in real time.
4. A firing binding adds to its action's value. A held analog input adds its value; a key, a press or a release adds 1. The amount goes on X or Y as `Axis` says, flipped by `bNegate`.

After an action with `bConsume = true`, every input it binds is consumed for the actions after it, so a lower context reads those inputs as released:

```
Menu   (10)  MenuUp   Keyboard.W, bConsume   W fires MenuUp, then W is consumed
Flight  (5)  Thrust   Keyboard.W             W reads as released: Thrust stays off
                                             the Input panel logs "Keyboard.W → Thrust (blocked: Menu consumes it)"
```

Last, each action settles by its type. A `Bool` is 1 or 0. An `Axis1D` is clamped to −1..1 and active when it is not 0, so A and D held together cancel out. An `Axis2D` is shortened to length 1 when longer, so a diagonal is not faster. `WasActionPressed` is true when the action is active now and was not last frame; each start and end goes into the Input panel's log, which keeps the last 60. While actions are muted, they are worked out from devices at rest, so held actions end as if released.

An action is one entry however many contexts bind it: the same name in two contexts is one action, and it must have one type. `FindAction` compares names without regard to case and returns an index, so find it once and read by id. `ClearActions` empties the list, and old ids stop being valid.

| Actions worked out once a frame | |
| --- | --- |
| What it buys | every reader in a frame sees the same values, and reading one is an array lookup by id; consuming and priorities are settled in one place |
| The catch | the fixed steps run 0 to 5 times a frame, so a press read in `OnFixedUpdate` is seen by every step of its frame and missed in a frame with no step; a key pressed and let go between two frames is never seen. Read presses in `OnUpdate`, or keep them in a member until a step uses them |
| How to see it | the Input panel: every context and action with its value, and the log of starts, ends and blocked inputs; no Insights counter |

## Next

[Guide 9](../Guides/09-ReadingInput.md) adds an action and reads it in a behavior.

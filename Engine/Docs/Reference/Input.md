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

| Part | Values |
| --- | --- |
| action `Type` | `Bool` (the default), `Axis1D` (−1 to 1), `Axis2D` (a direction; bind each one-axis input with `Axis = "X"` or `"Y"`) |
| `Input` | `Keyboard.<Key>`, `Mouse.Left`/`Right`/`Middle`/`Back`/`Forward`, `Gamepad.<Input>` |
| `Trigger` | `Held` (the default), `Pressed`, `Released`, `Hold` (after `HoldSeconds`) |
| `Negate`, `DeadZone` | flip the value; ignore small stick and trigger movement |
| context `Priority` | higher contexts read inputs first; an action with `Consume = true` hides its inputs from lower ones |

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
Input.ActivateContext("Game");
Input.ActivateContext("Flight");                  // when a run starts
Input.DeactivateContext("Menu");
```

`AddInputActions` reads the file with `FInputActionFile::Load(Registry, Id)`, which tools can call too. An action whose contexts are all off never fires. While the editor shows the game without giving it the controls, actions are muted.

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

Open the **Input** panel from the **Window** menu in Debug and Development builds, or start the game with `-ShowPanels=Debug.Input`. It lists every context and action with its value and bindings, live, while you press things. A context or action you don't see there is not loaded.

## Next

[Guide 9](../Guides/09-ReadingInput.md) adds an action and reads it in a behavior.

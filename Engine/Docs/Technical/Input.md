# Input

The input system connects keys, the mouse and gamepads to your game. You give each thing that a player can do a name, such as `Jump`. This is an action. Your code reads the action, and a file tells the engine which keys start it.

## Concepts

| Term | Meaning |
| --- | --- |
| Action | Something that the player can do, with a name and a value |
| Binding | One key, button, stick or mouse movement that drives an action |
| Context | A group of actions that you turn on and off together, such as `Flight` or `Menu` |
| Input asset | A `.asset` file in `Content/` that holds the contexts, actions and bindings |

## Add an action

### 1. Make the action

1. In the **Content Browser**, open the `Input` folder and double-click `Play`.
2. Click **+** over the actions, type a name such as `Crouch`, and press `Enter`. A new project already has `Move`, `Run`, `Jump` and `Look`.
3. Press the key for it.

That is all: the editor saves each change at once, and `Ctrl Z` takes it back. The dot beside an action turns green while its key is down, so you can try it without starting the game.

| To do this | Do this |
| --- | --- |
| Add another key | Click **+** over the keys, then press it |
| Use a mouse button | Click **Press a key…** itself with that button |
| Use the mouse's motion, or an input you do not have at hand | Click the arrow beside a key |
| Change what a key drives, such as left or right | Click **Up**, **Left**, **Down** or **Right** in its row. Each click goes to the next one |
| Change when a key fires, a dead zone or a scale | Click its row, then use the **Key** section |
| Rename or delete | `F2` or `Del` |

The actions are in the file `Content/Input/Play.asset`. You can also write its text by hand, below the `#~ data` line, such as this:

```toml
[Contexts.Play]
Priority = 0
Description = "While the player is in control"

[Contexts.Play.Actions.Jump]
Bindings = [
    { Input = "Keyboard.Space", Trigger = "Pressed" },
    { Input = "Gamepad.South", Trigger = "Pressed" },
]

[Contexts.Play.Actions.Run]
Bindings = [{ Input = "Keyboard.LeftShift" }, { Input = "Gamepad.LeftStickButton" }]

[Contexts.Play.Actions.Move]
Type = "Axis2D"
Bindings = [
    { Input = "Keyboard.D" },
    { Input = "Keyboard.A", bNegate = true },
    { Input = "Keyboard.W", Axis = "Y" },
    { Input = "Keyboard.S", Axis = "Y", bNegate = true },
    { Input = "Gamepad.LeftStick", DeadZone = 0.2 },
]
```

The editor sorts the contexts and actions by name, and keeps the comment at the top of the file but no others. This file makes one context, `Play`, with three actions. Space or the bottom gamepad button starts `Jump`. `Run` is on while the player holds Left Shift or pushes the left stick in. W, A, S, D or the left stick drives `Move`.

### 2. Name the file in the project

A new project already names `Play`. For another file:

1. In the editor, open **Edit > Settings > Scenes & Startup**.
2. Set **Input Actions** to your input file.

The engine loads the file before your game starts. In the editor, it loads the file again each time you select **Play**, so a changed key works at the next **Play**.

### 3. Turn on the context

The actions of a context do nothing until the context is on. Turn it on in `OnStart` of your game. `Application` is the `MApplication` that your game receives.

```cpp
#include "Input/Subsystems/SInputSubsystem.h"

Application.GetSubsystem<SInputSubsystem>().ActivateContext("Play");
```

A [Player Control](Gameplay.md#player-control) turns on `Play` for you. With one in the scene, skip this step.

### 4. Read the action

Find each action one time, in `OnSetup`. Then read it in `OnUpdate`.

```cpp
#include "Input/Subsystems/SInputSubsystem.h"

void BPlayerBehavior::OnSetup()
{
    Input = GetWorld().FindSubsystem<SInputSubsystem>();
    JumpAction = Input->FindAction("Jump");
    MoveAction = Input->FindAction("Move");
}

void BPlayerBehavior::OnUpdate(float DeltaTime)
{
    if (Input->WasActionPressed(JumpAction))
    {
        Jump();
    }
    const FVector2 Direction = Input->GetAxis2D(MoveAction);
}
```

`Input` is an `SInputSubsystem*` member, and the two actions are `FInputActionId` members.

## Common tasks

### Switch between play and a menu

1. Give the menu its own context, with a higher `Priority` than the play context.
2. Set `bConsume = true` on each menu action.
3. Call `ActivateContext("Menu")` when the menu opens.
4. Call `DeactivateContext("Menu")` when the menu closes.

The menu context reads its inputs first. `bConsume` hides those inputs from the play context, so the key that selects a menu item does not also fire the weapon.

When your player has a [Player Control](Gameplay.md#player-control), turn it off while the menu is open, and leave the `Play` context to it.

### Use a long press

Set the trigger to `Hold` and give a time in seconds:

```toml
{ Input = "Keyboard.F", Trigger = "Hold", HoldSeconds = 0.2 }
```

### Turn a camera with the mouse

Use an action of type `Delta2D`. Its value is how much to turn in this frame, so your code adds it and does not multiply it by the time. One action can use the mouse and a stick:

```toml
[Contexts.Play.Actions.Look]
Type = "Delta2D"
Bindings = [
    { Input = "Mouse.Motion", Scale = 0.15 },
    { Input = "Gamepad.RightStick", Scale = 180, DeadZone = 0.15 },
]
```

`Scale` is the strength. Here it is 0.15 degrees for each pixel of the mouse, and 180 degrees in each second for a stick that is pushed fully.

Mouse motion drives an action only while the game holds the mouse. Request it in each frame. This also hides the cursor and keeps it in place.

```cpp
Input->CaptureMouse();
const FVector2 Turn = Input->GetAxis2D(LookAction);
Yaw += Turn.X;
Pitch += Turn.Y;
```

### Zoom with the mouse wheel

Use an action of type `Delta1D`. `Scale` is the value of one notch. Read it with `GetAxis`.

```toml
[Contexts.Play.Actions.Zoom]
Type = "Delta1D"
Bindings = [{ Input = "Mouse.Wheel", Scale = 50 }]
```

### Use a touch screen

Bind an action to what a finger does:

```toml
[Contexts.Play.Actions.TurnPiece]
Bindings = [
    { Input = "Keyboard.Up", Trigger = "Pressed" },
    { Input = "Touch.Tap", Trigger = "Pressed" },
]

[Contexts.Play.Actions.DropPiece]
Bindings = [
    { Input = "Keyboard.Space", Trigger = "Pressed" },
    { Input = "Touch.SwipeDown", Trigger = "Pressed" },
]
```

Each finger does one thing: a tap, a swipe or a drag. While an active context binds a swipe, a drag starts only when it is clear that the finger does not swipe. For a long press, use `Touch.Press` with the `Hold` trigger.

A drag gives the part of the picture's height that the fingers moved in this frame, so it feels the same on each screen. In a `Delta2D` action, `Scale` is the value of the full height:

```toml
{ Input = "Touch.Drag", Scale = 90 }
```

To know where the fingers are, such as to put a piece where the player taps, ask for them:

```cpp
#include "Input/Objects/MPointers.h"

for (const FPointer& Pointer : Input->GetPointers().GetAll())
{
    if (!Pointer.bClaimed)
    {
        ShowMarkerAt(Pointer.Position);
    }
}
```

`Position` is in points of the window, and `Start` is where the finger went down. The mouse is in the list too while a button is down. A press with `bClaimed` is on a button of the [game UI](GameUI.md#play-with-fingers) or on a panel, and it is not for the game.

To try it without a touch screen, turn on **Touch with the Mouse** in the menu beside **Play**. The settings in the area `touch`, such as `touch.TapSeconds`, change what counts as a tap or a swipe.

### Drive an action from code

`DriveAction` gives an action a value for this frame, as a key does. The value goes through the context: it does nothing when no active context has the action.

```cpp
Input->DriveAction("Move", FVector2(0.0f, 1.0f));
```

### Show the correct key to the player

`GetActionKeys` returns the inputs of an action as text, such as `Left Shift / Mouse Left`. It returns the inputs of the device that the player used last: the keyboard and the mouse, the gamepad or the touch screen. The input editor shows the same names.

### Load a second input file

A tool or a small game in your game can have its own file. Load it with its asset id:

```cpp
if (const TResult<void> Added = Application.AddInputActions(MiniGameActions); Added.IsError())
{
    LLogLibrary::Error(LogGame, "Cannot load the input file: {}", Added.GetError().Message);
}
```

A context can be in one file only. The second file fails to load when it has a context that is already there.

### Read a key without an action

For a quick test, or for a tool that only you use, you can read a key or a mouse button directly:

```cpp
if (Input->WasKeyReleased(EKey::F))
{
    Shoot();
}
bAiming = Input->IsMouseButtonDown(EMouseButton::Right);
```

| Function | True |
| --- | --- |
| `IsKeyDown`, `IsMouseButtonDown` | While the player holds it |
| `WasKeyPressed`, `WasMouseButtonPressed` | In the frame when it goes down |
| `WasKeyReleased` | In the frame when it goes up |

Use actions for everything that a player does. A player cannot change a key that you read directly, and a gamepad does not work with it.

### Find missing actions at startup

Call `RequireActions` with the names that your game uses. It returns an error that contains the first missing name.

## Reference

### Context keys

| Key | Default | Meaning |
| --- | --- | --- |
| `Priority` | `0` | The context with the highest number reads its inputs first |
| `Description` | empty | A note for people |

When two active contexts have the same priority, the one that you activated last reads first.

### Action keys

| Key | Default | Meaning |
| --- | --- | --- |
| `Type` | `"Bool"` | The type of value. See the next table |
| `bConsume` | `false` | Hide the inputs of this action from contexts with a lower priority |
| `Description` | empty | A note for people |
| `Bindings` | empty | The list of inputs |

| Type | Value | Read it with |
| --- | --- | --- |
| `Bool` | On or off | `IsActionActive`, `WasActionPressed`, `WasActionReleased` |
| `Axis1D` | -1 to 1 | `GetAxis` |
| `Axis2D` | A vector with a maximum length of 1. X is right and Y is forward | `GetAxis2D` |
| `Delta1D` | How much to change in this frame, without a limit | `GetAxis` |
| `Delta2D` | How much to change in this frame on two axes, without a limit. X is right and Y is up | `GetAxis2D` |

### Binding keys

| Key | Default | Meaning |
| --- | --- | --- |
| `Input` | necessary | The device and the input, such as `"Keyboard.W"` |
| `Trigger` | `"Held"` | When the binding fires. See the next table |
| `HoldSeconds` | `0` | The time for the `Hold` trigger, in seconds |
| `bNegate` | `false` | Change the sign of the value |
| `Axis` | `"X"` | The axis that a key drives in an `Axis2D` action |
| `DeadZone` | `0` | Ignore stick and trigger values below this number |
| `Scale` | `1` | Multiply the value by this number, above 0. In a `Delta` action, it is the value of one pixel or one notch, or of one second for a key or a stick |

| Trigger | The binding fires |
| --- | --- |
| `Held` | while the input is down |
| `Pressed` | in the frame when the input goes down |
| `Released` | in the frame when the input goes up |
| `Hold` | while the input is down, after `HoldSeconds` |

### Input names

| Device | Names |
| --- | --- |
| `Keyboard` | `A` to `Z`, `Num0` to `Num9`, `F1` to `F12`, `Left`, `Right`, `Up`, `Down`, `Space`, `Enter`, `Escape`, `Tab`, `Backspace`, `Grave`, `LeftShift`, `RightShift`, `LeftControl`, `RightControl`, `LeftAlt`, `RightAlt`, `CapsLock`, `Insert`, `Delete`, `Home`, `End`, `PageUp`, `PageDown` |
| `Keyboard` signs | `Minus`, `Equals`, `LeftBracket`, `RightBracket`, `Backslash`, `Semicolon`, `Apostrophe`, `Comma`, `Period`, `Slash`, `IntlBackslash` for the key beside the left Shift that a US keyboard does not have |
| `Keyboard` number pad | `Numpad0` to `Numpad9`, `NumpadPeriod`, `NumpadAdd`, `NumpadSubtract`, `NumpadMultiply`, `NumpadDivide`, `NumpadEnter` |
| `Mouse` buttons | `Left`, `Right`, `Middle`, `Back`, `Forward` |
| `Mouse` movement | `MotionX`, `MotionY`, `Motion` for both, `Wheel`. Only for `Delta` actions |
| `Gamepad` buttons | `South`, `East`, `West`, `North`, `Back`, `Guide`, `Start`, `LeftShoulder`, `RightShoulder`, `LeftStickButton`, `RightStickButton`, `DPadUp`, `DPadDown`, `DPadLeft`, `DPadRight` |
| `Gamepad` axes | `LeftStickX`, `LeftStickY`, `RightStickX`, `RightStickY`, `LeftTrigger`, `RightTrigger` |
| `Gamepad` sticks | `LeftStick`, `RightStick` |
| `Touch` | `Press` while a finger is down, `Tap`, `SwipeLeft`, `SwipeRight`, `SwipeUp`, `SwipeDown` |
| `Touch` movement | `DragX`, `DragY`, `Drag` for both. Only for `Delta` actions |

A key name is a position on a US keyboard. A gamepad button name is also a position: `South` is A on an Xbox gamepad and Cross on a PlayStation gamepad.

## How it works

`SInputSubsystem` is a session subsystem that the Input module registers. It runs in the `BeginFrame` phase, so actions follow real time also when no world runs. In each frame, these steps happen before the world updates:

1. The window sends its events to the UI, then to `SInputSubsystem`. Each press gets one owner when it goes down: a panel of the tools, a widget of a game screen, or the game. It keeps that owner until it goes up. The window records whether the UI keeps the keyboard, and `SInputSubsystem` skips those keys. The game's picture in the editor is a panel too, but it shares its input with the game while the game runs, through `WUICanvasWidget::ShareInput`. Releases and the developer keys always reach it.
2. It reads the gamepad.
3. It reads the active contexts, from the highest priority to the lowest.
4. It adds the values of all bindings that fire, and limits the sum to the range of the action type. A `Delta` action has no limit.

## Debug

Open **Window > Debug > Input Monitor** in the editor or in the developer overlay of a game. It shows the contexts, the actions, and the inputs that a context blocked. Shipping builds do not have it.

## Limits

- The engine reads one gamepad at a time.
- `WasActionPressed` is true for one frame. Read it in `OnUpdate`. A frame can contain zero or many fixed steps, so `OnFixedUpdate` can miss it or see it two times.
- For a `Bool` action, a stick or a trigger counts as down at half of its range. The other types give each value above the dead zone.
- Two opposite keys that the player holds together give 0.

## Source

| Type | Responsibility |
| --- | --- |
| `SInputSubsystem` | Holds the state of the devices and gives the actions to the game |
| `MPointers` | The fingers and the mouse buttons that are down, and who has each of them |
| `MPointerOwner` | What can own a press. A tool or a widget of yours derives from it, and calls `GetPointers().Offer` in each frame that it shows |
| `MTouchGestures` | Makes taps, swipes and drags from the fingers |
| `MInputActions` | Calculates the actions from the contexts and bindings |
| `LInputActionFileLibrary` | Reads, checks and writes the text of input assets |
| `LInputEditorLibrary` | The input editor, in the tab of an input asset. It tries the actions with an `SInputSubsystem` of its own, so the game's input is not touched |
| `SInputMonitorToolSubsystem` | The Input Monitor: a session subsystem that keeps the newest action events and adds the panel |

The module is in `Engine/Source/Engine/Input`.

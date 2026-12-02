# 10. Input Actions

**Guide 10 of 18** · Previous: [9. Settings and the Console](09-SettingsAndConsole.md) · Next: [11. Building on the World](11-BuildingOnTheWorld.md) · [All guides](../README.md#guides)

[Guide 3](03-WritingGameCode.md#reading-input) read keys directly. A game that ships reads **actions** instead: "Jump", "Move", "Fire". A data file says which keys, mouse buttons and gamepad inputs drive each one, so the controls change without touching code, and a gamepad works next to the keyboard. In this guide you move a game from keys to actions.

You need: a game with startup data, as in [guide 4](04-AddingContent.md#step-4-make-it-the-startup-data).

## Step 1: Write the actions file

Create `Content/Input/MyGame.input`:

```toml
# Contexts group actions that are on at the same time
[Contexts.Play]
Priority = 0
Description = "While playing"

[Contexts.Play.Actions.Move]
Type = "Axis2D"
Bindings = [
    { Input = "Keyboard.W", Axis = "Y" },
    { Input = "Keyboard.S", Axis = "Y", Negate = true },
    { Input = "Keyboard.D" },
    { Input = "Keyboard.A", Negate = true },
    { Input = "Gamepad.LeftStick", DeadZone = 0.2 },
]

[Contexts.Play.Actions.Jump]
Bindings = [
    { Input = "Keyboard.Space", Trigger = "Pressed" },
    { Input = "Gamepad.South", Trigger = "Pressed" },
]
```

- `Move` is a 2D action: X is right, Y is forward. The W and S keys drive its Y axis; the left stick drives both.
- `Jump` is a `Bool` action (the default type). `Pressed` fires once when the key goes down; without a trigger, a binding fires while its input is held.
- Gamepad buttons are named by position: `South` is A on an Xbox pad. [Input](../Reference/Input.md#devices) lists every name.

## Step 2: Give the file an id

New content files need a `.meta` file with an id. Open the project in the Launcher, which imports new files before it builds, or import from a terminal:

```sh
Engine/Binaries/Debug/Launcher -ImportContent=Projects/MyGame/MyGame.project
```

The log names the new id. Add it to your startup data, next to your sprites:

```toml
# Content/GameData.toml
[Input]
Actions = "5a8b610d-8d1d-46bd-849e-2791899122f8"
```

## Step 3: Load the actions and find them

In `OnStart`, add the file's actions, find the ones you read, and turn on the context:

```cpp
void MMyGame::OnStart(MApplication& Application)
{
    const TResult<FAssetId> ActionsId = Application.GetStartupData()->GetAssetId("Input.Actions");
    const TResult<void> Added = ActionsId.IsOk() ? Application.AddInputActions(ActionsId.GetValue()) : TResult<void>(ActionsId.GetError());
    if (Added.IsError())
    {
        FLog::Error(LogMyGame, "{}", Added.GetError().Message);
        Application.RequestExit(1);
        return;
    }

    MInput& Input = Application.GetInput();
    MoveAction = Input.FindAction("Move");
    JumpAction = Input.FindAction("Jump");
    Input.ActivateContext("Play");
}
```

```cpp
// In the class
/** Moves the player */
FInputActionId MoveAction;

/** Makes the player jump */
FInputActionId JumpAction;
```

A mistake in the file, such as `Keyboard.Q2` or a misspelled key, stops the game with the file and the place.

## Step 4: Read the actions

```cpp
void MMyGame::OnFixedUpdate(MApplication& Application, float FixedDeltaTime)
{
    const FVector2 Direction = Application.GetInput().GetAxis2D(MoveAction);
    Position += Direction * Speed * FixedDeltaTime;
}

void MMyGame::OnUpdate(MApplication& Application, float DeltaTime)
{
    if (Application.GetInput().WasActionPressed(JumpAction))
    {
        StartJump();
    }
}
```

- `GetAxis2D` is never longer than 1, so moving diagonally is not faster.
- Read `WasActionPressed` in `OnUpdate`, like `WasKeyPressed`; `OnFixedUpdate` reads held values such as `GetAxis2D` and `IsActionActive`.

## Step 5: Switch contexts

Turn contexts on and off as the game changes screens. A pause menu, for example:

```toml
[Contexts.Pause]
Priority = 10
Description = "While the pause menu is open"

[Contexts.Pause.Actions.Resume]
Consume = true
Bindings = [{ Input = "Keyboard.Escape", Trigger = "Pressed" }, { Input = "Gamepad.Start", Trigger = "Pressed" }]
```

```cpp
Input.DeactivateContext("Play");
Input.ActivateContext("Pause");
```

A context with a higher priority reads its inputs first. With `Consume = true`, contexts below it do not see the inputs of that action, so Escape cannot also reach a lower context while the menu is open.

## Step 6: Try it in the Input panel

Run the game in Debug or Development, press **F1**, and choose **Window → Input**. The panel shows the gamepad in use, every context with a box to turn it on or off, each action's live value and bindings, and what happened recently, including inputs that a context consumed. Plug in a gamepad: the log and the panel name it.

Moon Miner reads all its controls this way; its `Content/Input/MoonMiner.input` is a complete example with three contexts, a mouse binding and a `Hold` trigger.

## Next

[11. Building on the World](11-BuildingOnTheWorld.md): put your game's things in the world as entities, move them with behaviours, and let the engine draw them. [Input](../Reference/Input.md) has every key of the actions file and every call.

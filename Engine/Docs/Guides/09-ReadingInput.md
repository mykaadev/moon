# 9. Reading Input

**Guide 9 of 12** · Previous: [8. Making a Prefab](08-MakingAPrefab.md) · Next: [10. Testing and Profiling](10-TestingAndProfiling.md)

You will write the player's controls in an input file, and read them from a behavior that walks the player.

You need: a scene with a player sprite in it (guide 5).

Gameplay reads **actions**, such as Move or Jump, not keys, and the input file says which keys, buttons and sticks drive each one. Actions live in **contexts**, such as Play or Menu, that the game turns on and off.

## 1. Write the input file

Create `Content/Input/MyGame.input`:

```toml
[Contexts.Play]
Priority = 0
Description = "While playing"

[Contexts.Play.Actions.Move]
Type = "Axis2D"
Description = "Walk"
Bindings = [
    { Input = "Keyboard.D" },
    { Input = "Keyboard.A", bNegate = true },
    { Input = "Keyboard.W", Axis = "Y" },
    { Input = "Keyboard.S", Axis = "Y", bNegate = true },
    { Input = "Gamepad.LeftStick", DeadZone = 0.2 },
]
```

- **Type**: `Bool` (the default) for buttons, `Axis1D` for -1 to 1, `Axis2D` for a direction.
- **Trigger**: `Held` (the default), `Pressed`, `Released`, or `Hold` with `HoldSeconds`.
- A context with a higher **Priority** reads first; `bConsume = true` on an action hides its inputs from the contexts below.

The open editor gives the new file its id at once, as in guide 3.

## 2. Load it

Name the file in your scene settings, as the rock was named in guide 8:

```cpp
/** The player's controls */
MPROPERTY(EditAnywhere, AssetType("InputActions"))
FAssetId InputActions{};
```

Pick **MyGame.input** in **World Settings → My Game**. Then add its actions and turn the context on when the game starts:

```cpp
const FMyGameSettings Settings = FScene::GetSettings<FMyGameSettings>(Application.GetWorld());
if (const TResult<void> Added = Application.AddInputActions(Settings.InputActions); Added.IsError())
{
    FLog::Error(LogMyGame, "{}", Added.GetError().Message);
    Application.RequestExit(1);
    return;
}
(void)Application.GetInput().ActivateContext("Play");
```

A mistake in the file, such as a misspelled key, stops here with the file and the place.

## 3. Read it in a behavior

Find the action once in `OnSetup`, and read it each step:

```cpp
// Walks its entity the way the player pushes the Move action
class MWalker final : public MBehavior
{
public: // Functions
    /** Finds the player's input and the Move action */
    void OnSetup() override
    {
        Input = GetWorld().GetSubsystem<MInput>();
        if (Input != nullptr)
        {
            MoveAction = Input->FindAction("Move");
        }
    }

    /** Moves the entity one step */
    void OnFixedUpdate(float FixedDeltaTime) override
    {
        if (Input == nullptr)
        {
            return;
        }
        FVector& Location = GetEntity().Edit<FTransformComponent>().Local.Location;
        const FScenePlane Plane = FScenePlane::Of(GetWorld());
        const FVector2 Step = Input->GetAxis2D(MoveAction) * (Speed * FixedDeltaTime);
        Location = Plane.FromPlane(Plane.ToPlane(Location) + Step, Plane.GetDepth(Location));
    }

public: // Variables
    /** Centimeters per second */
    MPROPERTY(EditAnywhere)
    float Speed = 300.0f;

private: // Variables
    /** The player's input, or null in a world without it */
    MInput* Input = nullptr;

    /** The Move action */
    FInputActionId MoveAction;
};
```

- `GetAxis2D` is never longer than 1, so walking diagonally is not faster.
- `FScenePlane` turns the 2D step into the scene's plane, top-down or side view.
- A test world has no input, so the behavior checks for null.
- A held value like Move is safe to read in `OnFixedUpdate`. Read a single press with `WasActionPressed` in `OnUpdate`: actions are worked out once a frame, not once a step ([why](../Reference/Input.md#working-out-the-actions)).

Register it, rebuild, add **Walker** to the player, and press **Play**.

## 4. Watch it

Open **Window → Debug → Input** in the editor, or press **F1** in the game and choose **Window → Input**. The panel shows each context with a box to turn it on or off, each action's live value, and what happened recently. Plug in a gamepad: the panel names it.

Moon Miner's `MShipController` reads Turn, Thrust, Brake and Mine this way, from `Content/Input/MoonMiner.input`.

## Next

[Input](../Reference/Input.md) lists every input name. [10. Testing and Profiling](10-TestingAndProfiling.md) checks the game and finds slow frames.

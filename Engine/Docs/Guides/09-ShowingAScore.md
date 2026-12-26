# 9. Showing a Score

**Guide 9 of 12** · Previous: [Making a Prefab](08-MakingAPrefab.md) · Next: [Testing and Profiling](10-TestingAndProfiling.md)

In this guide, you finish the game. The screen shows the number of coins, and each coin makes a sound.

## Before you start

- Make the coin prefab from [guide 8](08-MakingAPrefab.md).

## 1. Copy a font and a sound

1. Open `Projects\Playground\Content` in File Explorer. This sample game has both.
2. Make the folders `Fonts`, `Sounds` and `UI` in `Projects\CoinPilot\Content`.
3. Copy `JetBrainsMono-Bold.asset` and its license, `JetBrainsMono-OFL.txt`, from its `Fonts` folder into yours.
4. Copy `Coin.asset` from its `Sounds` folder into yours.

Each `.asset` file holds the whole font or sound, so a copy is all that the game needs.

## 2. Design the score

A **style** is a font, a size and a color with a name. A **widget** file is a screen: it puts texts and pictures in front of the game.

1. Open the `UI` folder in the Content Browser.
2. Right-click the empty ground, select **New > Style**, and call it `HudStyle`.
3. Double-click it. Click the row *Text*, and set three values on the right:

| Field | Value |
| --- | --- |
| **Name** | `Score` |
| **Font** | `JetBrainsMono-Bold` |
| **Font Size** | `32` |

4. Go back to the `UI` folder, select **New > Widget**, and call it `Hud`. Two assets in one folder need two names.
5. Double-click it, and select `HudStyle` in **Styles**, below **Screen**.
6. Click **Add Widget** and select **Text**. Set its values:

| Field | Value |
| --- | --- |
| **Anchor** | The top left square |
| **Offset** | `20`, `20` |
| **Style** | `Score` |
| **Text** | `COINS {Coins}` |

![The widget editor with one text at the top left of the screen, and its fields on the right](Images/Guide-Score.png)

The editor saves each change. The code will replace `{Coins}` with a number.

## 3. Show it

A project can have a class for the game itself. It starts with the game, and it can draw on the screen.

1. Make `MCoinPilotGame.cpp` in `Source/CoinPilot/Private`:

```cpp
#include "Application/Objects/MApplication.h"
#include "Application/Objects/MGame.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "CoinPilot/Behaviors/BShipBehavior.h"
#include "GameUI/Objects/MWidgetScreen.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Rendering/Types/FCameraView.h"

// The game: shows how many coins the ship has
class MCoinPilotGame final : public MGame
{
public: // Functions
    void OnStart(MApplication& Application) override
    {
        const TResult<FAssetEntry> Widget = Application.GetSubsystem<MAssetRegistry>().Resolve("UI/Hud", FGameUIAssetTypes::Widget);
        if (Widget.IsOk())
        {
            TResult<TUniquePtr<MWidgetScreen>> Loaded = MWidgetScreen::Load(Application, Widget->Id);
            if (Loaded.IsOk())
            {
                Hud = Loaded.StealValue();
            }
        }
    }

    void OnUpdate(MApplication& Application, float /*DeltaTime*/) override
    {
        if (Application.GetSubsystem<SInputSubsystem>().WasKeyPressed(EKey::Escape))
        {
            Application.QuitGame();
        }
        const FEntity Ship = Application.GetWorld().FindEntity("Ship");
        if (const BShipBehavior* Pilot = Ship.IsValid() ? Ship.FindBehavior<BShipBehavior>() : nullptr)
        {
            Bindings.Texts.Add("Coins", FString::Format("{}", Pilot->Coins));
        }
    }

    void OnDrawUI(const WUICanvasWidget& Canvas, const TOptional<FCameraView>& /*View*/) override
    {
        if (Hud.IsValid())
        {
            Hud->Draw(Canvas, Bindings);
        }
    }

private: // Variables
    /** The score on the screen */
    TUniquePtr<MWidgetScreen> Hud;

    /** The values that the score shows */
    FWidgetBindings Bindings;
};

IMPLEMENT_GAME(MCoinPilotGame)
```

Read it from the top:

- `OnStart` runs one time. It loads the widget.
- `OnUpdate` runs for each frame. `QuitGame` ends the game when you press `Escape`; in the Editor, that stops Play. It also puts the number of coins into the text.
- `OnDrawUI` draws the score over the scene.
- `IMPLEMENT_GAME` tells the build which class is the game.

## 4. Add the sound

1. Add two includes to `BCoinBehavior.h`:

```cpp
#include "Audio/Subsystems/SSoundPlayerSubsystem.h"
#include "Audio/Types/FSoundCue.h"
```

2. Add a variable at the end of the class:

```cpp
public: // Variables
    /** The sound it makes when the ship collects it */
    MPROPERTY(EditAnywhere)
    FSoundCue CollectSound;
```

3. Play it, above `GetEntity().Destroy();`:

```cpp
if (SSoundPlayerSubsystem* Player = GetWorld().FindSubsystem<SSoundPlayerSubsystem>())
{
    Player->Play(CollectSound);
}
```

4. Save the scene, then press `Ctrl Alt R`.
5. Open the `Coin` prefab.
6. Drag `Sounds/Coin` onto **Sound**, below **Collect Sound**.
7. Save, go back to the *Field* tab and play.

## Result

![The finished game: a ship, some coins, and the text COINS 3 in the corner](Images/Guide-CoinPilot.png)

You made a complete game. [Game UI](../Technical/GameUI.md) and [Audio](../Technical/Audio.md) show what else you can do.

## Next

[Guide 10: Testing and Profiling](10-TestingAndProfiling.md)

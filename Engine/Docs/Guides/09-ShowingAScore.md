# 9. Showing a Score

**Guide 9 of 13** · Previous: [Making a Prefab](08-MakingAPrefab.md) · Next: [Testing and Profiling](10-TestingAndProfiling.md)

In this guide, you finish the game. The screen shows the number of coins, and each coin makes a sound.

## Before you start

- Make the coin prefab from [guide 8](08-MakingAPrefab.md).

## 1. Copy a font and a sound

1. Run this in a terminal, in the `moon` folder:

```sh
cd Projects/CoinPilot/Content
mkdir -p Fonts Sounds UI
cp ../../MoonMiner/Content/Fonts/JetBrainsMono-Bold.ttf ../../MoonMiner/Content/Fonts/JetBrainsMono-OFL.txt Fonts/
cp ../../MoonMiner/Content/Sounds/Ore.wav Sounds/Coin.wav
cd ../../..
```

## 2. Design the score

Two text files describe what is on the screen. A **style** is a font, a size and a color. A **widget** file puts texts and pictures on the screen.

1. Select `JetBrainsMono-Bold` in the Content Browser.
2. Press `Ctrl K` and run **Copy Asset Id**.
3. Make `Hud.style` in `Content/UI`, and paste the id into it:

```toml
[[Style]]
Name = "Score"
Font = "paste the font's id here"
FontSize = 32
Color = "#FFFFFFFF"
```

4. Select `Hud` in the Content Browser and copy its id the same way.
5. Make `Hud.widget` in `Content/UI`, with the style's id:

```toml
[Widget]
Styles = "paste the style's id here"

[[Node]]
Name = "Score"
Type = "Text"
Anchor = "TopLeft"
Offset = [20, 20]
Style = "Score"
Text = "COINS {Coins}"
```

The code will replace `{Coins}` with a number.

## 3. Show it

1. Add two includes to `MCoinPilotGame.h`:

```cpp
#include "GameUI/MWidgetScreen.h"
#include "Rendering/FCameraView.h"
```

2. Add this function below `OnUpdate`:

```cpp
void OnDrawUI(const SUICanvas& Canvas, const TOptional<FCameraView>& View) override;
```

3. Add two variables at the end of the class:

```cpp
/** The score on the screen */
TUniquePtr<MWidgetScreen> Hud;

/** The values that the score shows */
FWidgetBindings Bindings;
```

4. Add `#include "Behaviors/MShip.h"` and `#include "GameUI/FGameUIAssetTypes.h"` to `MCoinPilotGame.cpp`.
5. Load the widget at the end of `OnStart`:

```cpp
const TResult<FAssetEntry> Widget = Application.GetSubsystem<MAssetRegistry>().Resolve("UI/Hud", FGameUIAssetTypes::Widget);
if (Widget.IsOk())
{
    TResult<TUniquePtr<MWidgetScreen>> Loaded =
        MWidgetScreen::Load(Application.GetSubsystem<MRenderAssets>(), Application.GetUI(), Widget->Id);
    if (Loaded.IsOk())
    {
        Hud = Loaded.StealValue();
    }
}
```

6. Give it the number at the end of `OnUpdate`:

```cpp
const MEntity Ship = Application.GetWorld().FindEntity("Ship");
if (const MShip* Pilot = Ship.IsValid() ? Ship.FindBehavior<MShip>() : nullptr)
{
    Bindings.Texts.Add("Coins", FString::Format("{}", Pilot->Coins));
}
```

7. Draw it, above the `IMPLEMENT_GAME` line:

```cpp
void MCoinPilotGame::OnDrawUI(const SUICanvas& Canvas, const TOptional<FCameraView>& /*View*/)
{
    if (Hud.IsValid())
    {
        Hud->Draw(Canvas, Bindings);
    }
}
```

## 4. Add the sound

1. Add two includes to `MCoin.h`:

```cpp
#include "Audio/FSoundCue.h"
#include "Audio/MSoundPlayer.h"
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
if (MSoundPlayer* Player = GetWorld().FindSubsystem<MSoundPlayer>())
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

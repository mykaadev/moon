# 22. Menus and Saved Games

**Guide 22 of 26** · Previous: [Growing a Forest](21-GrowingAForest.md) · Next: [Settings and Commands](23-SettingsAndCommands.md)

In this guide, you give the player a goal: light every lantern of the island. The game has a pause menu, the sound of the sea and a volume, and it remembers everything after it closes.

## Before you start

- Make a player that walks, as in [guide 14](14-WalkingAround.md).
- Make the `Lantern` prefab from [guide 17](17-ModelsAndMaterials.md), and place three of them.
- Island has C++ code, as in [guide 5](05-YourFirstBehavior.md#1-add-code-to-the-project).

## 1. Lanterns that the player lights

1. Make `BLanternBehavior.h` in `Source/Island/Private/Island/Behaviors`:

```cpp
#pragma once

#include "Gameplay/Characters/Behaviors/BPlayerControlBehavior.h"
#include "Physics3D/Types/FBody3DEvents.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Objects/MWorld.h"

// A lantern that the player lights by coming near
class BLanternBehavior final : public BBehavior
{
public: // Functions
    void OnSetup() override
    {
        GetEntity().FindOrAddComponent<FBody3DEvents>().OnTouchBegin.Add(this, &BLanternBehavior::OnTouchBegin);
        SetLit(bLit);
    }

    void OnTouchBegin(const FTouch3D& Touch)
    {
        if (Touch.Other.FindBehavior<BPlayerControlBehavior>() != nullptr)
        {
            SetLit(true);
        }
    }

    void SetLit(bool bInLit)
    {
        bLit = bInLit;
        GetEntity().EditComponent<CStaticMeshComponent>().EmissiveScale = bLit ? 1.0f : 0.0f;
    }

    bool IsLit() const { return bLit; }

private: // Variables
    /** True once it burns */
    MPROPERTY(EditAnywhere)
    bool bLit = false;
};
```

**Emissive Scale** is the light of the flame, as in guide 17: `0` turns it off.

2. Save the scene, then press `Ctrl Alt R`.
3. Double-click the `Lantern` prefab in the Content Browser, and select *Lantern* in the Outliner.
4. Add a **Collider 3D**. Set its **Radius** to `150`, and turn on **Sensor**.
5. Add the **Lantern** behavior.
6. Press `Ctrl S`, and go back to the tab of your scene.

Play, and walk to a lantern. It burns when you are near.

## 2. The screen

The counter and the menu are one **widget** file. In [guide 9](09-ShowingAScore.md) you made a widget in the editor. This time you write it as text, because it has many parts. Both ways make the same file.

1. Make the folder `UI` in `Projects\Island\Content`, and the text file `Look.style` in it:

```toml
[[Style]]
Name = "Counter"
FontSize = 26

[[Style]]
Name = "Title"
FontSize = 40

[[Style]]
Name = "Shade"
Background = "#0A1420A0"

[[Style]]
Name = "Button"
FontSize = 22
Color = "#E8EEF4FF"
Background = "#24384CE0"
FocusBackground = "#F2A23CFF"
FocusColor = "#1A1206FF"
```

2. Make the text file `Menu.widget` in the same folder:

```toml
[Widget]

[[Node]]
Name = "Counter"
Style = "Counter"
What = { Type = "TextContent", Text = "Lanterns {Lit} / {Total}" }
Offset = [24, 20]

[[Node]]
Name = "Shade"
Style = "Shade"
Anchor = "Fill"
Visible = "Paused"

[[Node]]
Name = "Title"
Parent = "Shade"
Style = "Title"
What = { Type = "TextContent", Text = "Paused" }
Anchor = "Center"
Offset = [0, -150]

[[Node]]
Name = "Resume"
Parent = "Shade"
Style = "Button"
What = { Type = "ButtonContent", Text = "Resume", Align = "Center" }
Anchor = "Center"
Offset = [0, -80]
Size = [280, 44]

[[Node]]
Name = "Quieter"
Parent = "Shade"
Style = "Button"
What = { Type = "ButtonContent", Text = "-", Align = "Center" }
Anchor = "Center"
Offset = [-118, -26]
Size = [44, 44]

[[Node]]
Name = "Volume"
Parent = "Shade"
Style = "Counter"
What = { Type = "TextContent", Text = "Volume {Volume}" }
Anchor = "Center"
Offset = [0, -26]

[[Node]]
Name = "Louder"
Parent = "Shade"
Style = "Button"
What = { Type = "ButtonContent", Text = "+", Align = "Center" }
Anchor = "Center"
Offset = [118, -26]
Size = [44, 44]

[[Node]]
Name = "Again"
Parent = "Shade"
Style = "Button"
What = { Type = "ButtonContent", Text = "Start Again", Align = "Center" }
Anchor = "Center"
Offset = [0, 28]
Size = [280, 44]

[[Node]]
Name = "Quit"
Parent = "Shade"
Style = "Button"
What = { Type = "ButtonContent", Text = "Quit", Align = "Center" }
Anchor = "Center"
Offset = [0, 82]
Size = [280, 44]
```

3. Go to the Editor. The Content Browser shows `Look` and `Menu` in `UI`.
4. Double-click `Menu`, and select `Look` in **Styles**, below **Screen**.

Everything after `Shade` is inside it: `Parent` says so. `Visible = "Paused"` shows the menu only when the code says that the game is paused.

![The widget editor with the pause menu](Images/Guide-MenuEditor.png)

## 3. The sound of the sea

1. Make a folder `Sounds` in the Content Browser and open it.
2. Drag `Waves.wav` from `Engine\Docs\Guides\Files` onto the Editor.
3. Go back to the tab of your scene, press `Ctrl Shift N` for an empty entity, and call it `Waves`.
4. Add a **Sound**. In its part **Sound**, set **Sound** to `Waves`. In **Reach**, set **Far** to `8000`.
5. Put it at the coast.
6. Press `Ctrl S`.

The sea is loud at the coast and quiet at the house. It stops while the game is paused, because it belongs to the scene.

## 4. What the game remembers

A **save game** is a struct that the engine writes to a file. Every `MPROPERTY` in it is saved.

1. Make the folder `Types` in `Source/Island/Private/Island`, and the file `FProgress.h` in it:

```cpp
#pragma once

#include "Core/CoreMinimal.h"

// What the game remembers after it closes
struct FProgress final
{
    /** The names of the lanterns that burn */
    MPROPERTY()
    TArray<FString> Lanterns;
};
```

2. Make `MIslandGame.cpp` in the folder `Source/Island/Private/Island`:

```cpp
#include "Application/Objects/MApplication.h"
#include "Application/Objects/MGame.h"
#include "Application/SaveGame/Objects/MSaveGames.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Audio/Types/FAudioSettings.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "GameUI/Objects/MWidgetScreen.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "Input/Subsystems/SInputSubsystem.h"
#include "Island/Behaviors/BLanternBehavior.h"
#include "Island/Types/FProgress.h"
#include "Rendering/Types/FCameraView.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Objects/MWorld.h"

/** The log category of the game */
static constexpr FLogCategory LogIsland("Island");

// The game: counts the lanterns, pauses, and keeps the progress
class MIslandGame final : public MGame
{
public: // Functions
    void OnStart(MApplication& Application) override
    {
        Sound = &Application.GetSubsystem<MSettingRegistry>().GetSettings<FAudioSettings>();
        const MAssetRegistry& Assets = Application.GetSubsystem<MAssetRegistry>();
        if (const TResult<FAssetEntry> Screen = Assets.Resolve("UI/Menu", FGameUIAssetTypes::Widget); Screen.IsOk())
        {
            TResult<TUniquePtr<MWidgetScreen>> Loaded = MWidgetScreen::Load(Application, Screen->Id);
            if (Loaded.IsOk())
            {
                Menu = Loaded.StealValue();
            }
        }
        if (const TResult<bool> Loaded = Application.GetSaveGames().Load("Progress", Progress); Loaded.IsError())
        {
            LLogLibrary::Warning(LogIsland, "The progress cannot load: {}", Loaded.GetError().Message);
            Progress = FProgress();
        }
        Begin(Application);
    }

    void OnUpdate(MApplication& Application, float /*DeltaTime*/) override
    {
        FindLitLanterns(Application);
        const FString Clicked = bPaused && Menu.IsValid() ? Menu->GetClickedButton() : FString();
        const SInputSubsystem& Input = Application.GetSubsystem<SInputSubsystem>();
        if (Input.WasKeyPressed(EKey::Escape) || Input.WasKeyPressed(EKey::P) || Clicked == "Resume")
        {
            Pause(Application, !bPaused);
        }
        else if (Clicked == "Quieter" || Clicked == "Louder")
        {
            const float Volume = LMathLibrary::Clamp(Sound->Volume + (Clicked == "Louder" ? 0.1f : -0.1f), 0.0f, 1.0f);
            Application.SetUserSetting("audio.Volume", FString::Format("{:.1f}", Volume));
        }
        else if (Clicked == "Again")
        {
            Progress.Lanterns.Clear();
            Save(Application);
            Application.ResetWorld();
            (void)Application.LoadScene(Application.GetStartupScene());
            Begin(Application);
        }
        else if (Clicked == "Quit")
        {
            Application.QuitGame();
        }
    }

    void OnDrawUI(const WUICanvasWidget& Canvas, const TOptional<FCameraView>& /*View*/) override
    {
        FWidgetBindings Bindings;
        Bindings.Texts.Add("Lit", FString::Format("{}", Progress.Lanterns.Num()));
        Bindings.Texts.Add("Total", FString::Format("{}", Lanterns.Num()));
        Bindings.Texts.Add("Volume", FString::Format("{:.0f}", Sound->Volume * 100.0f));
        Bindings.Flags.Add("Paused", bPaused);
        if (Menu.IsValid())
        {
            Menu->Draw(Canvas, Bindings);
        }
    }

private: // Functions
    /** Finds the lanterns of the level and lights the saved ones */
    void Begin(MApplication& Application)
    {
        Lanterns.Clear();
        Application.GetWorld().Each<CStaticMeshComponent>([this](FEntity Entity, const CStaticMeshComponent&)
        {
            if (Entity.FindBehavior<BLanternBehavior>() != nullptr)
            {
                Lanterns.Add(Entity);
            }
        });
        for (const FEntity& Lantern : Lanterns)
        {
            Lantern.FindBehavior<BLanternBehavior>()->SetLit(Progress.Lanterns.Contains(FString(Lantern.GetName())));
        }

        Pause(Application, false);
    }

    /** Adds each lantern that burns to the progress, and saves when there is a new one */
    void FindLitLanterns(MApplication& Application)
    {
        for (const FEntity& Lantern : Lanterns)
        {
            const FString Name = FString(Lantern.GetName());
            if (Lantern.FindBehavior<BLanternBehavior>()->IsLit() && !Progress.Lanterns.Contains(Name))
            {
                Progress.Lanterns.Add(Name);
                Save(Application);
            }
        }
    }

    /** Holds the world and shows the menu, or goes on */
    void Pause(MApplication& Application, bool bInPaused)
    {
        bPaused = bInPaused;
        Application.SetWorldRunning(!bPaused);
    }

    /** Writes the progress to its file */
    void Save(MApplication& Application)
    {
        if (const TResult<void> Saved = Application.GetSaveGames().Save("Progress", Progress); Saved.IsError())
        {
            LLogLibrary::Error(LogIsland, "The progress cannot be saved: {}", Saved.GetError().Message);
        }
    }

private: // Variables
    /** The counter and the pause menu */
    TUniquePtr<MWidgetScreen> Menu;

    /** How loud the game is; the settings keep it up to date */
    const struct FAudioSettings* Sound = nullptr;

    /** What the player reached */
    FProgress Progress;

    /** The lanterns of the level */
    TArray<FEntity> Lanterns;

    /** True while the menu is open */
    bool bPaused = false;
};

IMPLEMENT_GAME(MIslandGame)
```

Read it from the top:

- `OnStart` loads the screen and the progress. Without a save, `Load` changes nothing, and the values are those of `FProgress`.
- `OnUpdate` looks which button the player clicked. The names are those in `Menu.widget`.
- `P` pauses as well as `Escape`, because `Escape` stops Play in the Editor.
- `Pause` stops the world: the player, the physics and the sounds in it. The game class and its screens continue. The camera lets go of the mouse, so the player can click.
- `FindLitLanterns` saves at the moment when a lantern begins to burn. The game can close at any time, and nothing is lost.
- The volume is not in `FProgress`. `audio.Volume` is a **setting** of the engine, and `SetUserSetting` keeps it for the player.
- `Begin` also runs after **Start Again**, which loads the level a second time.

3. Press `Ctrl Alt R`.

## 5. Try it

1. Play, and light one lantern. The counter says *Lanterns 1 / 3*.
2. Press `P`. Make the game quieter, and click **Quit**.
3. Play again. The lantern burns, and the volume is as you left it.
4. Press `P` and click **Start Again**.

The save is a text file, `%APPDATA%\Island\SaveGames\Progress.sav`. Open it to see what is in it. The names of the lanterns are there, so give each lantern a name of its own.

## Result

![The pause menu over the island, with the buttons Resume, Start Again and Quit](Images/Guide-PauseMenu.png)

Island has a goal, a menu and a memory. [Save Games](../Technical/SaveGames.md) shows several slots, and what happens when you change the struct. [Game UI](../Technical/GameUI.md) and [Audio](../Technical/Audio.md) tell you the rest.

## Next

[Guide 23: Settings and Commands](23-SettingsAndCommands.md)

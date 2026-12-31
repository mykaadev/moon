# 23. Settings and Commands

**Guide 23 of 26** · Previous: [Menus and Saved Games](22-MenusAndSavedGames.md) · Next: [Extending the Editor](24-ExtendingTheEditor.md)

In this guide, you hide treasures on the island, and give each person who works on the game a way to change the hunt.

Three kinds of people change values, and each kind has its own place:

| Who | What they need | What you make |
| --- | --- | --- |
| A designer | Values that belong to one scene | **Scene settings**, in the editor |
| A player or a tester | A value to change while the game runs | A **setting** with a name, such as `r.VSync` |
| You | An action that helps you to test | A **console command**, such as `stat fps` |

## Before you start

- Make a player that walks, as in [guide 14](14-WalkingAround.md), on a ground with a collider.
- Add C++ code to the project, as in [guide 5](05-YourFirstBehavior.md#1-add-code-to-the-project).

> [!TIP]
> To start here, make a project called `Island` from the **3D Third Person** template. It has a player and a ground already. Then add the code.

## 1. Describe the values

1. Make `FTreasureSettings.h` in `Source/Island/Private/Island/Types`:

```cpp
#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FWorldAssetTypes.h"

// For designers: what each scene hides
struct FTreasureSettings final
{
    /** What the player looks for */
    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Prefab))
    FAssetId Treasure;

    /** How many there are */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Count = 12;

    /** How far from the middle of the scene they can be */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Units("cm"))
    float Distance = 1500.0f;

    /** Another number hides them in other places */
    MPROPERTY(EditAnywhere)
    int32 Seed = 1;
};
```

2. Make `FHuntSettings.h` beside it:

```cpp
#pragma once

#include "Core/CoreMinimal.h"

// For players and testers: the setting hunt.TreasureSize
struct FHuntSettings final
{
    static constexpr FStringView Prefix = "hunt";
    static constexpr FStringView Section = "Treasure Hunt";

    MPROPERTY(Setting, ClampMin(0.1f), ClampMax(5.0f), Tooltip("How large the treasures are. Large ones are easy to find"))
    float TreasureSize = 0.5f;
};
```

`FTreasureSettings` is for the designer. It is plain data, and each member is an `MPROPERTY`, as in a component.

`FHuntSettings` is for the player and the tester. `Setting` makes a setting of the member. Its name is the prefix, a dot and the member: `hunt.TreasureSize`.

## 2. Write the hunt

The hunt belongs to no single entity, so it is a **subsystem**. The world makes one and runs it.

1. Make the folder `Subsystems` in `Source/Island/Private/Island`, and the file `STreasureHuntSubsystem.h` in it:

```cpp
#pragma once

#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Math/Types/FRandomStream.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Gameplay/Characters/Behaviors/BCharacterBehavior.h"
#include "Gameplay/Characters/Behaviors/BPlayerControlBehavior.h"
#include "Island/Types/FHuntSettings.h"
#include "Island/Types/FTreasureSettings.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Subsystems/SSubsystem.h"

// Hides the treasures of a scene, and takes the ones that the player reaches
class STreasureHuntSubsystem final : public SSubsystem
{
public: // Functions
    static void RegisterSubsystem(MComponentRegistry& Types)
    {
        FSubsystemType Type;
        Type.Group = ETickGroup::PostPhysics;
        Types.RegisterSubsystem<STreasureHuntSubsystem>(MoveTemp(Type));
    }

    void Initialize(MSession& Session) override
    {
        Commands = &Session.GetSubsystem<MCommandRegistry>();
        Prefabs = &Session.GetSubsystem<SPrefabLibrarySubsystem>();
        Settings = &Session.GetSubsystem<MSettingRegistry>().GetSettings<FHuntSettings>();
    }

    void OnStart(MWorld& World) override
    {
        Rules = LSceneLibrary::GetSettings<FTreasureSettings>(World);
        Random = FRandomStream(static_cast<uint64>(Rules.Seed));

        FCommandDesc Next("hunt next", "Go to a Treasure");
        Next.Category = "Island";
        Next.Description = "Puts the player at the nearest treasure.";
        Next.bCheat = true;
        Next.Run = [this, &World](const FCommandArguments&) { return GoToNext(World); };
        Commands->Register(MoveTemp(Next));
    }

    void Deinitialize() override { Commands->Unregister("hunt next"); }

    void OnFixedUpdate(MWorld& World, float /*FixedDeltaTime*/) override
    {
        if (Hidden < Rules.Count && Rules.Treasure.IsValid())
        {
            HideOne(World);
        }
        const BPlayerControlBehavior* const Player = BPlayerControlBehavior::FindPlayer(World);
        for (int32 Index = Treasures.Num() - 1; Index >= 0; --Index)
        {
            const FTransform& Place = Treasures[Index].GetComponent<CTransformComponent>().Local;
            if (Place.Scale.X != Settings->TreasureSize)
            {
                Treasures[Index].EditComponent<CTransformComponent>().Local.Scale = FVector::One() * Settings->TreasureSize;
            }
            if (Player != nullptr && GetDistance(*Player, Treasures[Index]) < 150.0f)
            {
                Treasures[Index].Destroy();
                Treasures.RemoveAt(Index);
            }
        }
    }

private: // Functions
    /** Tries one place: from high above it, down to what is there */
    void HideOne(MWorld& World)
    {
        const SPhysics3DSubsystem* const Physics = World.FindSubsystem<SPhysics3DSubsystem>();
        const float Angle = Random.FloatInRange(0.0f, 2.0f * LMathLibrary::Pi);
        const float Away = Rules.Distance * LMathLibrary::Sqrt(Random.Fraction());
        const FVector Above(LMathLibrary::Cos(Angle) * Away, LMathLibrary::Sin(Angle) * Away, 20000.0f);
        const TOptional<FHit3D> Ground = Physics != nullptr
            ? Physics->CastRay(Above, Above - FVector::Up() * 40000.0f, FEntity())
            : TOptional<FHit3D>();
        if (!Ground.IsSet())
        {
            return;
        }
        const TResult<FEntity> Treasure = Prefabs->Instantiate(World, Rules.Treasure);
        if (Treasure.IsOk())
        {
            Treasure->EditComponent<CTransformComponent>().Local.Location = Ground->Point;
            Treasures.Add(*Treasure);
        }
        ++Hidden;
    }

    /** Puts the player at the nearest treasure, and says how many are left */
    TResult<FCommandResult> GoToNext(MWorld& World)
    {
        const BPlayerControlBehavior* const Player = BPlayerControlBehavior::FindPlayer(World);
        if (Player == nullptr || Treasures.IsEmpty())
        {
            return MakeError("There is no treasure to go to.");
        }
        FEntity Nearest = Treasures[0];
        for (const FEntity Treasure : Treasures)
        {
            Nearest = GetDistance(*Player, Treasure) < GetDistance(*Player, Nearest) ? Treasure : Nearest;
        }
        Player->GetEntity().FindBehavior<BCharacterBehavior>()->Teleport(Nearest.GetComponent<CTransformComponent>().Local.Location);
        return FCommandResult(FString::Format("{} left.", Treasures.Num() - 1));
    }

    [[nodiscard]] static float GetDistance(const BPlayerControlBehavior& Player, FEntity Treasure)
    {
        const FVector Feet = Player.GetEntity().GetComponent<CTransformComponent>().World.Location;
        return (Treasure.GetComponent<CTransformComponent>().Local.Location - Feet).Length();
    }

private: // Variables
    MCommandRegistry* Commands = nullptr;
    SPrefabLibrarySubsystem* Prefabs = nullptr;
    const FHuntSettings* Settings = nullptr;

    /** What the designer chose for this scene */
    FTreasureSettings Rules;

    /** Gives the places */
    FRandomStream Random = FRandomStream(1);

    /** How many it hid so far */
    int32 Hidden = 0;

    /** The ones that nobody found yet */
    TArray<FEntity> Treasures;
};
```

Read it from the top:

- `RegisterSubsystem` tells the world that there is this subsystem, and that it runs after the physics. The build finds it by itself.
- `Initialize` finds the services of the engine. The settings keep `FHuntSettings` up to date, so the code only reads it.
- `OnStart` runs when the game starts to play. It reads the scene settings and registers the command. `Deinitialize` removes the command, because the Editor starts your game many times.
- `OnFixedUpdate` hides one treasure in each step, until there are enough. A line from the sky down finds the ground. Then it takes the treasures that the player reaches.
- `bCheat` keeps the command out of the game that you give to players.

2. Open `MIslandModule.cpp` in `Source/Island/Private`. The module tells the engine what the game adds. Behaviors, components and subsystems register themselves, but settings need a line:

```cpp
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Island/Types/FHuntSettings.h"
#include "Island/Types/FTreasureSettings.h"
#include "World/Registries/MComponentRegistry.h"

// The game's module; its components and behaviors register themselves, subsystems and settings go here
class MIslandModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        Registries.GetRegistry<MSettingRegistry>().Register<FHuntSettings>();
        Registries.GetRegistry<MComponentRegistry>().RegisterSceneSettings<FTreasureSettings>();
    }
};

IMPLEMENT_MODULE(MIslandModule)
```

If your `Register` has lines from other guides, keep them.

3. Save the scene, then press `Ctrl Alt R`.

## 3. Be the designer

First, make a treasure:

1. In the Content Browser, open `Blockout/Prefabs` and select **Ball**.
2. Click **Duplicate**. The copy is in your own folder `Prefabs`.
3. Select the copy, press `F2` and call it `Treasure`.
4. Double-click it, select *Ball* in the Outliner, and set **Material** in **Static Mesh** to `Pickup`.
5. Press `Ctrl S`, and go back to the tab of your scene.

Then use it:

6. Click the sky in the Viewport, so that nothing is selected. Details shows **World Settings**.
7. Find **Treasure Settings**, and set **Treasure** to your prefab.
8. Save the scene, and press `Alt P`.

![Pink balls lie on the island, and Details shows the Treasure Settings](Images/Guide-Settings.png)

Walk to a treasure to take it. Change **Count**, **Distance** or **Seed**, and play again.

## 4. Be the tester

1. Press `Alt P`.
2. Press `Shift F1` to get the mouse back from the game.
3. Click **Search or run** in the top bar, type `hunt.TreasureSize 2` and press `Enter`. The treasures grow at once.
4. Type `hunt next` and press `Enter`. You stand at the nearest treasure, and take it.

A change in the bar ends when the program closes. To keep one for everybody, go to **Edit > Settings > Treasure Hunt**. In the game itself, the key `` ` `` opens the same bar.

## Result

The island hides treasures, and nobody needs the code to change the hunt. [Settings and Console](../Technical/SettingsAndConsole.md) shows files, launch arguments and all the settings of the engine.

## Next

[Guide 24: Extending the Editor](24-ExtendingTheEditor.md)

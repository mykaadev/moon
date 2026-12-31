# 26. Making It Fast

**Guide 26 of 26** · Previous: [Adding a Picture Effect](25-AddingAPictureEffect.md)

In this guide, you put a flock of gulls over the island. It is slow on purpose. You find the slow line, you make it many times faster, and you measure to be sure.

## Before you start

- Have a 3D project with C++ code and a scene that you can play, such as Island after [guide 14](14-WalkingAround.md).
- [Guide 10](10-TestingAndProfiling.md) shows what a frame is, and how to open Insights.

## 1. Write the flock

1. Make `BFlockBehavior.h` in `Source/Island/Private/Island/Behaviors`:

```cpp
#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/Math/Types/FRandomStream.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

// Many gulls that circle around this entity and keep out of each other's way
class BFlockBehavior final : public BBehavior
{
public: // Functions
    void OnSetup() override
    {
        FRandomStream Random(7);
        const FVector Middle = GetEntity().ComputeWorldTransform().Location;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const float Angle = Random.FloatInRange(0.0f, 2.0f * LMathLibrary::Pi);
            const float Away = Random.FloatInRange(0.4f, 1.0f) * Radius;
            Places.Add(Middle + FVector(LMathLibrary::Cos(Angle) * Away, LMathLibrary::Sin(Angle) * Away, Random.FloatInRange(-300.0f, 300.0f)));
            Ways.Add(FVector(-LMathLibrary::Sin(Angle), LMathLibrary::Cos(Angle), 0.0f) * Speed);

            const FEntity Gull = GetWorld().CreateEntity("Gull");
            Gull.AddComponent<CTransformComponent>().Local.Scale = FVector(0.5f, 1.4f, 0.1f);
            CStaticMeshComponent& Picture = Gull.AddComponent<CStaticMeshComponent>();
            Picture.Mesh = Mesh;
            Picture.bCastShadows = false;
            Gulls.Add(Gull);
        }
    }

    void OnFixedUpdate(float FixedDeltaTime) override
    {
        const FVector Middle = GetEntity().ComputeWorldTransform().Location;
        Pushes.SetNum(Places.Num());
        FindPushes();
        for (int32 Index = 0; Index < Places.Num(); ++Index)
        {
            // Around the middle, back to it when too far out, and away from the others
            const FVector Out = Places[Index] - Middle;
            const FVector Around = FVector(-Out.Y, Out.X, 0.0f).GetSafeNormal() * Speed;
            const FVector Back = Out * -LMathLibrary::Max(Out.Length() / Radius - 1.0f, 0.0f);
            const FVector Wanted = Around + Back + Pushes[Index] * Speed;
            Ways[Index] = Ways[Index] + (Wanted - Ways[Index]) * LMathLibrary::Min(2.0f * FixedDeltaTime, 1.0f);
            Places[Index] = Places[Index] + Ways[Index] * FixedDeltaTime;

            FTransform& Local = Gulls[Index].EditComponent<CTransformComponent>().Local;
            Local.Location = Places[Index];
            Local.Rotation = FQuat::FromAxisAngle(FVector::Up(), LMathLibrary::Atan2(Ways[Index].Y, Ways[Index].X));
        }
    }

private: // Functions
    /** Finds for each gull which way the others push it */
    void FindPushes()
    {
        ENGINE_TRACE_SCOPE("Island.FindPushes");
        for (int32 Index = 0; Index < Places.Num(); ++Index)
        {
            Pushes[Index] = FVector();
            for (int32 Other = 0; Other < Places.Num(); ++Other)
            {
                AddPush(Index, Other);
            }
        }
    }

    /** Pushes the gull Index away from the gull Other, when they are near */
    void AddPush(int32 Index, int32 Other)
    {
        const FVector Way = Places[Index] - Places[Other];
        const float Distance = Way.Length();
        if (Other != Index && Distance < Room)
        {
            Pushes[Index] = Pushes[Index] + Way.GetSafeNormal() * (1.0f - Distance / Room);
        }
    }

public: // Variables
    /** What a gull looks like */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Mesh))
    FAssetId Mesh;

    /** How many there are */
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Count = 4000;

    /** How far from this entity they fly */
    MPROPERTY(EditAnywhere, ClampMin(100.0f), Units("cm"))
    float Radius = 3000.0f;

    /** How fast they fly */
    MPROPERTY(EditAnywhere, Units("cm/s"))
    float Speed = 600.0f;

    /** How much room each one wants around it */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Units("cm"))
    float Room = 150.0f;

private: // Variables
    /** The gulls, and for each one its place, its velocity and the push of the others */
    TArray<FEntity> Gulls;
    TArray<FVector> Places;
    TArray<FVector> Ways;
    TArray<FVector> Pushes;
};
```

One behavior moves all the gulls. Each gull circles around the middle, and the others push it away when they come too near. Only the function `FindPushes` finds those pushes.

`ENGINE_TRACE_SCOPE` makes a **zone**: it measures the time until the end of its block. The name is yours. Give a zone to each part of your game that can become slow.

2. Save the scene, then press `Ctrl Alt R`.

## 2. Place it

1. Right-click the ground in the Viewport and select **Place Here > Empty Entity**. Call it `Flock`.
2. Set the **Z** of its **Location** to `1500`.
3. Add the **Flock** component, and set its **Mesh** to **Cone**.
4. Save the scene and press `Alt P`.

![Thousands of gulls circle over the island](Images/Guide-Gulls.png)

The gulls fly, but the game stutters. If it does not, your computer is fast: set **Count** to `8000`.

## 3. Find the slow part

Do not guess. Measure.

1. While the game plays, press `Shift F1` to free the mouse.
2. Select **Window > Debug > Insights**, wait some seconds, and click **Stop Recording**.
3. Click one of the tall bars.
4. Look at the **Timers** list. The longest time is at the top. Follow it down: `World.FixedUpdate` holds the time of your behaviors, and nearly all of it is `Island.FindPushes`.

![Insights with one tall bar selected. Nearly all of its time is in Island.FindPushes](Images/Guide-SlowFrame.png)

5. Write down the **Inclusive** time of `Island.FindPushes`.

Why is it slow? `FindPushes` compares each gull with each other gull. For 4000 gulls, that is 16 million pairs, in each step. With two times as many gulls, it is four times as slow. But only near gulls push, so nearly all of that work is for nothing.

## 4. Ask a better question

Do not ask "how far is each gull?" Ask "which gulls are near?" Divide the sky into square cells as wide as **Room**. All that can push a gull are in its own cell and the eight around it.

1. Replace the function `FindPushes` in `BFlockBehavior.h` with these three:

```cpp
    /** Finds for each gull which way the others push it */
    void FindPushes()
    {
        ENGINE_TRACE_SCOPE("Island.FindPushes");
        Cells.Clear();
        for (int32 Index = 0; Index < Places.Num(); ++Index)
        {
            Cells.FindOrAdd(GetCell(Places[Index].X, Places[Index].Y)).Add(Index);
        }
        for (int32 Index = 0; Index < Places.Num(); ++Index)
        {
            FindPush(Index);
        }
    }

    /** Finds which way the others push the gull Index: only those in its cell and the eight around it */
    void FindPush(int32 Index)
    {
        Pushes[Index] = FVector();
        for (const float X : {-Room, 0.0f, Room})
        {
            for (const float Y : {-Room, 0.0f, Room})
            {
                if (const TArray<int32>* const Near = Cells.Find(GetCell(Places[Index].X + X, Places[Index].Y + Y)))
                {
                    for (const int32 Other : *Near)
                    {
                        AddPush(Index, Other);
                    }
                }
            }
        }
    }

    /** The number of the cell at X and Y; each cell is as wide as Room */
    [[nodiscard]] int64 GetCell(float X, float Y) const
    {
        return static_cast<int64>(LMathLibrary::Floor(X / Room)) * 1000000 + static_cast<int64>(LMathLibrary::Floor(Y / Room));
    }
```

2. Add the cells at the end of the class, below `Pushes`:

```cpp
    /** The gulls in each cell, by the number of the cell */
    TMap<int64, TArray<int32>> Cells;
```

3. Press `Ctrl S`, then `Ctrl Alt R`, and measure again as in part 3.

The game is smooth, and the time of `Island.FindPushes` is a small part of what you wrote down. The gulls fly as before.

This is the usual order: first do less work, and only then do the work faster.

## 5. Use all the cores

Your code runs on one core of the processor. The **job system** divides a loop between all of them.

1. Add an include to `BFlockBehavior.h`:

```cpp
#include "Core/Jobs/Objects/MJobSystem.h"
```

2. In `FindPushes`, replace the second `for` loop, the one that calls `FindPush`:

```cpp
        GetWorld().FindSubsystem<MJobSystem>()->ParallelFor(Places.Num(), 64, [this](int32 Begin, int32 End, int32)
        {
            for (int32 Index = Begin; Index < End; ++Index)
            {
                FindPush(Index);
            }
        });
```

`ParallelFor` gives each core some gulls, and returns when all are done. This is safe for one reason: each call reads places that nobody changes, and writes only to `Pushes` of its own gulls. Jobs must not touch entities, so the loop that moves the gulls stays as it is.

3. Build and measure again. Insights now shows blocks of your work on the rows of the workers.

> [!NOTE]
> Starting a job takes time too. For a hundred gulls, the plain loop is as fast. Measure, and keep a job only when it wins.

## Result

You found a slow part with a measurement, and you know that the fix works because you measured again. [Performance](../Technical/Performance.md) lists what else makes a game fast, and [Jobs](../Technical/Jobs.md) has more ways to use the cores.

## Next

You finished the second course. [The docs](../README.md) list the technical pages for each part of the engine, and the [tour](../Tour/README.md) shows how the engine itself works.

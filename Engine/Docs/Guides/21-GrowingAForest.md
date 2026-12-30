# 21. Growing a Forest

**Guide 21 of 26** · Previous: [Adding Water](20-AddingWater.md) · Next: [Menus and Saved Games](22-MenusAndSavedGames.md)

In this guide, you let code plant hundreds of palms. You set one number, the **seed**, and the whole forest comes from it. The same seed always grows the same forest.

## Before you start

- Make the land from [guide 19](19-MakingTheLand.md). At the least, you need a scene with a terrain. The water from [guide 20](20-AddingWater.md) is welcome: the palms keep out of it.
- Island has C++ code, as in [guide 5](05-YourFirstBehavior.md#1-add-code-to-the-project). The files go into the folder `Island/Behaviors` in `Source/Island/Private`.

## 1. Make a palm

1. In the Content Browser, make a folder `Things` in `Content`, if you do not have it from [guide 17](17-ModelsAndMaterials.md), and open it.
2. Drag `Palm.glb` from `Engine\Docs\Guides\Files` onto the Editor, and click **Import**.
3. Drag `Palm` from the Content Browser into the Viewport.
4. Add a **Collider 3D**, so that the player cannot walk through the trunk:

| Field | Value |
| --- | --- |
| **Shape** | `Capsule` |
| **Radius** | `25` |
| **Height** | `500` |
| **Offset** | `0`, `0`, `250` |

5. Right-click the palm in the Viewport and select **Make Prefab**.
6. Delete the palm from the scene. The code plants the others.

## 2. Write the forest

Make `BForestBehavior.h` in `Source/Island/Private/Island/Behaviors`:

```cpp
#pragma once

#include "Assets/Types/FAssetId.h"
#include "Physics3D/Subsystems/SPhysics3DSubsystem.h"
#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"
#include "ProceduralContent/Points/Libraries/LPointsLibrary.h"
#include "ProceduralContent/Points/Libraries/LScatterLibrary.h"
#include "Terrain/Components/CTerrainComponent.h"
#include "Water/Subsystems/SWaterSubsystem.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Splines/Components/CSplineComponent.h"
#include "World/Splines/Objects/MSplinePath.h"
#include "World/Types/FWorldAssetTypes.h"

// Grows trees on the terrain around its entity. The same seed always grows the same forest
class BForestBehavior final : public BBehavior
{
public: // Functions
    void OnStart() override
    {
        // Groves where the noise is high, and clearings where it is low
        const FPointDensity Density = [this](FVector2 Place)
        {
            return LMathLibrary::Clamp(LNoiseLibrary::Sample(Groves, Seed, Place) * 4.0f + Cover, 0.0f, 1.0f);
        };
        const FVector2 Corner(Radius, Radius);
        Points = LScatterLibrary::PoissonDisk(FVector2::Zero() - Corner, Corner, Spacing, Seed, Density);
        LPointsLibrary::Randomize(Points, Variety);

        // The road and the rivers, to keep free
        GetWorld().Each<CSplineComponent>([this](FEntity Entity, const CSplineComponent& Spline)
        {
            Paths.Add(MSplinePath(Spline, Entity.ComputeWorldTransform()));
        });
    }

    void OnUpdate(float /*DeltaTime*/) override
    {
        for (int32 Count = 0; Count < TreesPerFrame && Next < Points.Num(); ++Count)
        {
            Plant(Points[Next]);
            ++Next;
        }
    }

private: // Functions
    /** Plants a tree at Point, where the ground suits one */
    void Plant(const FProceduralPoint& Point)
    {
        const SPhysics3DSubsystem* const Physics = GetWorld().FindSubsystem<SPhysics3DSubsystem>();
        SPrefabLibrarySubsystem* const Prefabs = GetWorld().FindSubsystem<SPrefabLibrarySubsystem>();
        if (Physics == nullptr || Prefabs == nullptr)
        {
            return;
        }
        const FVector Middle = GetEntity().ComputeWorldTransform().Location;
        const FVector Place = Middle + Point.Location;
        const FVector High = FVector::Up() * 10000.0f;
        const TOptional<FHit3D> Hit = Physics->CastRay(Place + High, Place - High);
        if (!Hit.IsSet() || Hit->Normal.Z < 0.8f || IsTaken(*Hit))
        {
            return;
        }
        const TResult<FEntity> Planted = Prefabs->Instantiate(GetWorld(), Tree, GetEntity());
        if (Planted.IsError())
        {
            return;
        }
        FTransform& Local = Planted->EditComponent<CTransformComponent>().Local;
        Local.Location = Hit->Point - Middle;
        Local.Rotation = FQuat::FromAxisAngle(FVector::Up(), LMathLibrary::DegreesToRadians(Point.Yaw));
        Local.Scale = FVector::One() * Point.Scale;
    }

    /** True where something else than dry, open ground is */
    [[nodiscard]] bool IsTaken(const FHit3D& Hit) const
    {
        const FEntity Ground = Hit.Entity.GetParent();
        if (!Ground.IsValid() || !Ground.HasComponent<CTerrainComponent>())
        {
            return true;
        }
        const SWaterSubsystem* const Water = GetWorld().FindSubsystem<SWaterSubsystem>();
        if (Water != nullptr && Water->GetDepth(Hit.Point - FVector::Up() * Beach) > 0.0f)
        {
            return true;
        }
        const FVector2 Place(Hit.Point.X, Hit.Point.Y);
        for (const MSplinePath& Path : Paths)
        {
            const FSplinePlace Near = Path.FindNearestFlat(Place);
            if (FVector2::Distance(FVector2(Near.Location.X, Near.Location.Y), Place) < Near.Width * 0.5f + PathGap)
            {
                return true;
            }
        }
        return false;
    }

public: // Variables
    /** The prefab of a tree */
    MPROPERTY(EditAnywhere, AssetType(FWorldAssetTypes::Prefab))
    FAssetId Tree;

    /** The number that the whole forest comes from */
    MPROPERTY(EditAnywhere)
    int32 Seed = 1;

    /** How far the forest reaches from its entity along X and Y */
    MPROPERTY(EditAnywhere, Units("cm"))
    float Radius = 17000.0f;

    /** The least distance between two trees */
    MPROPERTY(EditAnywhere, Units("cm"))
    float Spacing = 600.0f;

    /** How much of the land the groves cover, from about -2 for none to 2 for all of it */
    MPROPERTY(EditAnywhere)
    float Cover = 0.0f;

    /** The noise that places the groves */
    MPROPERTY(EditAnywhere)
    FNoiseSettings Groves;

    /** How much the trees differ in turn and size */
    MPROPERTY(EditAnywhere)
    FPointJitter Variety;

    /** How high above water the first trees grow */
    MPROPERTY(EditAnywhere, Units("cm"))
    float Beach = 150.0f;

    /** How far trees stay away from roads and rivers */
    MPROPERTY(EditAnywhere, Units("cm"))
    float PathGap = 300.0f;

    /** How many places it looks at in a frame. Fewer keep the speed even */
    MPROPERTY(EditAnywhere)
    int32 TreesPerFrame = 10;

private: // Variables
    /** Where trees may stand, and the next one to plant */
    TArray<FProceduralPoint> Points;
    int32 Next = 0;

    /** The lines to keep free */
    TArray<MSplinePath> Paths;
};
```

It works in three steps:

1. **Scatter.** `PoissonDisk` spreads points over the land, never nearer to each other than `Spacing`. This looks natural, because real trees also need room.
2. **Thin out.** The **density** says how likely a point stays. Here it comes from **noise**, a smooth random value for each place. Where it is high, a grove grows. Where it is low, there is a clearing.
3. **Plant.** A ray from above finds the ground. The point is skipped when the ray hits something other than the terrain, such as the roof of the house, when the ground is steep or wet, and when a road or a river is near.

## 3. Plant it

1. Save the scene, then press `Ctrl Alt R`.
2. Press `Ctrl Shift N` for an empty entity, and call it `Forest`. Set its **Location** to `0`, `0`, `0`.
3. Add **Forest**, and set these values:

| Field | Value |
| --- | --- |
| **Tree** | `Palm`, the prefab |
| **Scale**, in **Groves** | `5000` |
| **Min Scale** and **Max Scale**, in **Variety** | `0.7` and `1.2` |

4. Save, and press `Alt P`.

The forest grows around you. Walk into it.

5. Press `Escape`, change **Seed** to `2`, and play again. The groves are at other places.
6. Try **Cover** too: `-1` leaves a few groves, and `1` leaves a few clearings.

Nothing of the forest is in the scene file. It has only the numbers.

## 4. Keep the speed even

To plant one palm costs little time, but to plant all of them in one frame stops the game for a moment. So the code looks at ten places in a frame. See the difference:

1. Set **Trees Per Frame** to `100000` and play.
2. Select **Window > Debug > Insights**, click **Stop Recording**, and look at the bars. One of the first is much taller than the others: this is the whole forest in one frame.
3. Set the value back to `10` and record again. The work is still the same, but no frame waits for it.

Use this for all work that does not have to be complete at once.

> [!TIP]
> The palms are cheap to draw, although there are many. They share one mesh, and the engine draws all copies together.

## Result

![Groves of palms on the island](Images/Guide-Forest.png)

The island is green, and you can grow another one with one number. [Procedural Content](../Technical/ProceduralContent.md) has the other parts for worlds that code makes, such as caves, villages and biomes.

## Next

[Guide 22: Menus and Saved Games](22-MenusAndSavedGames.md)

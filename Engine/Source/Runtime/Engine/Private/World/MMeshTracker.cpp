#include "World/MMeshTracker.h"

#include "Components/Data/Components.h"
#include "Meshes/MeshesTypes.h"
#include "World/MWorld.h"

void MMeshTracker::SetEditRules(TFunction<bool(MEntity)> InIsHidden, bool bInDimInactive)
{
    IsHidden = MoveTemp(InIsHidden);
    bDimInactive = bInDimInactive;
    Reset();
}

void MMeshTracker::Reset()
{
    bResetNext = true;
}

bool MMeshTracker::Gather(MWorld& World, float Alpha, TArray<FRenderMesh>& OutSets, TArray<int32>& OutRemoved)
{
    ++Gathers;

    // A world seen for the first time starts its list; one seen before keeps it, as a list lasts as long as its world
    const uint64 Serial = World.GetSerial();
    if (!Lists.Contains(Serial))
    {
        Lists.Add(Serial, World.WatchChanges<FTransformComponent, FStaticMeshComponent>());
    }
    const TArray<MEntity> Changed = World.TakeChanges(Lists.FindChecked(Serial));
    const bool bReset = bResetNext || Serial != WorldSerial;
    WorldSerial = Serial;
    bResetNext = false;
    if (bReset)
    {
        Slots.Clear();
        FreeSlots.Clear();
        SentIn.Clear();
        World.Each<FStaticMeshComponent, FTransformComponent>([this, Alpha, &OutSets, &OutRemoved](MEntity Entity, const FStaticMeshComponent&, const FTransformComponent&)
        {
            Consider(Entity, Alpha, OutSets, OutRemoved);
        });
    }
    else
    {
        for (const MEntity Entity : Changed)
        {
            Consider(Entity, Alpha, OutSets, OutRemoved);
        }

        // What stopped since the last gather is sent once more, where it came to rest
        for (const uint32 Number : LastMoved)
        {
            Consider(World.GetEntity(Number), Alpha, OutSets, OutRemoved);
        }
    }

    // What moves is placed anew each frame, between its last step and this one
    LastMoved.Clear();
    for (const uint32 Number : World.GetMovedNumbers())
    {
        Consider(World.GetEntity(Number), Alpha, OutSets, OutRemoved);
        LastMoved.Add(Number);
    }
    return bReset;
}

void MMeshTracker::Consider(MEntity Entity, float Alpha, TArray<FRenderMesh>& OutSets, TArray<int32>& OutRemoved)
{
    const uint32 Number = Entity.GetNumber();
    const int32* const Found = Slots.Find(Number);
    if (Found != nullptr && SentIn[*Found] == Gathers)
    {
        return;
    }
    const FStaticMeshComponent* const Mesh = Entity.IsValid() ? Entity.Find<FStaticMeshComponent>() : nullptr;
    const FTransformComponent* const Transform = Mesh != nullptr ? Entity.Find<FTransformComponent>() : nullptr;
    const bool bActive = Transform != nullptr && Entity.IsActive();
    const bool bDraws = Transform != nullptr && Mesh->bVisible && Mesh->Mesh.IsValid() && (bActive || bDimInactive) && !(IsHidden && IsHidden(Entity));
    if (!bDraws)
    {
        if (Found != nullptr)
        {
            OutRemoved.Add(*Found);
            FreeSlots.Add(*Found);
            Slots.Remove(Number);
        }
        return;
    }

    int32 Slot = Found != nullptr ? *Found : IndexNone;
    if (Slot == IndexNone)
    {
        if (!FreeSlots.IsEmpty())
        {
            Slot = FreeSlots.Pop();
        }
        else
        {
            Slot = SentIn.Num();
            SentIn.Add(0);
        }
        Slots.Add(Number, Slot);
    }
    SentIn[Slot] = Gathers;

    // An entity that is off shows darkly, so it can still be found, and gives off no light
    FColor Tint = Mesh->Tint;
    float EmissiveScale = Mesh->EmissiveScale;
    if (!bActive)
    {
        Tint = {static_cast<uint8>(Tint.R / 3), static_cast<uint8>(Tint.G / 3), static_cast<uint8>(Tint.B / 3), Tint.A};
        EmissiveScale = 0.0f;
    }
    OutSets.Add({
        .Mesh = Mesh->Mesh,
        .Transform = Transform->bMoved ? FTransform::Blend(Transform->PreviousWorld, Transform->World, Alpha) : Transform->World,
        .Tint = Tint,
        .bCastShadows = Mesh->bCastShadows,
        .EmissiveScale = EmissiveScale,
        .Cell = Mesh->Cell,
        .bMoved = Transform->bMoved,
        .Id = Number,
        .Slot = Slot,
    });
}

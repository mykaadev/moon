#include "Rendering/Objects/MMeshTracker.h"

#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Assets/Meshes/Types/MeshesTypes.h"
#include "World/Clips/Components/CPoseComponent.h"
#include "World/Components/CDetailRulesComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

void MMeshTracker::SetEditRules(TFunction<bool(FEntity)> InIsHidden, bool bInDimInactive)
{
    IsHidden = MoveTemp(InIsHidden);
    bDimInactive = bInDimInactive;
    Reset();
}

void MMeshTracker::Reset()
{
    bResetNext = true;
}

bool MMeshTracker::Gather(
    MWorld& World, float Alpha, TArray<FRenderMesh>& OutSets, TArray<int32>& OutRemoved, MWorld* Overlay)
{
    ++Gathers;
    const bool bReset = bResetNext || World.GetSerial() != WorldSerial;
    WorldSerial = World.GetSerial();
    bResetNext = false;
    if (bReset)
    {
        Slots[0].Clear();
        Slots[1].Clear();
        Particles.Clear();
        FreeSlots.Clear();
        SentIn.Clear();
    }

    // Another overlay empties the last one's slots, and its list goes with it
    const uint64 NewOverlay = Overlay != nullptr ? Overlay->GetSerial() : 0;
    const bool bNewOverlay = NewOverlay != OverlaySerial;
    if (bNewOverlay && OverlaySerial != 0)
    {
        Lists.Remove(OverlaySerial);
        for (const TEntityMap<int32>::FPair& Each : Slots[1])
        {
            OutRemoved.Add(Each.Value);
            FreeSlots.Add(Each.Value);
        }
        Slots[1].Clear();
    }
    OverlaySerial = NewOverlay;

    LastMoved = MoveTemp(Moved);
    Moved.Clear();
    GatherWorld(World, false, bReset, Alpha, OutSets, OutRemoved);
    if (Overlay != nullptr)
    {
        GatherWorld(*Overlay, true, bReset || bNewOverlay, Alpha, OutSets, OutRemoved);
    }
    return bReset;
}

void MMeshTracker::GatherWorld(
    MWorld& World, bool bOverlay, bool bAll, float Alpha, TArray<FRenderMesh>& OutSets, TArray<int32>& OutRemoved)
{
    // A world seen first starts its list; one seen before keeps it
    const uint64 Serial = World.GetSerial();
    if (!Lists.Contains(Serial))
    {
        Lists.Add(Serial, World.WatchChanges<CTransformComponent, CStaticMeshComponent, CPoseComponent, CDetailRulesComponent>());
    }
    const TArray<FEntity> Changed = World.TakeChanges(Lists.FindChecked(Serial));
    if (bAll)
    {
        World.Each<CStaticMeshComponent, CTransformComponent>(
            [this, bOverlay, Alpha, &OutSets, &OutRemoved](FEntity Entity, const CStaticMeshComponent&,
                const CTransformComponent&)
        {
            Consider(Entity, bOverlay, Alpha, OutSets, OutRemoved);
        });
    }
    else
    {
        for (const FEntity Entity : Changed)
        {
            Consider(Entity, bOverlay, Alpha, OutSets, OutRemoved);
        }

        // What stopped since the last gather is sent once more, where it came to rest
        for (const uint64 Key : LastMoved)
        {
            if ((Key >= GetKey(0, true)) == bOverlay)
            {
                Consider(World.GetEntity(static_cast<uint32>(Key)), bOverlay, Alpha, OutSets, OutRemoved);
            }
        }
    }

    // What moves is placed anew each frame, between its last step and this one
    for (const uint32 Number : World.GetMovedNumbers())
    {
        Consider(World.GetEntity(Number), bOverlay, Alpha, OutSets, OutRemoved);
        Moved.Add(GetKey(Number, bOverlay));
    }
}

uint64 MMeshTracker::GetKey(uint32 Number, bool bOverlay)
{
    return static_cast<uint64>(bOverlay ? 1 : 0) << 32 | Number;
}

void MMeshTracker::Consider(
    FEntity Entity, bool bOverlay, float Alpha, TArray<FRenderMesh>& OutSets, TArray<int32>& OutRemoved)
{
    const uint32 Number = Entity.GetNumber();
    TEntityMap<int32>& Placed = Slots[bOverlay ? 1 : 0];
    const int32* const Found = Placed.Find(Number);
    if (Found != nullptr && SentIn[*Found] == Gathers)
    {
        return;
    }
    const CStaticMeshComponent* const Mesh = Entity.IsValid() ? Entity.FindComponent<CStaticMeshComponent>() : nullptr;
    const CTransformComponent* const Transform = Mesh != nullptr ? Entity.FindComponent<CTransformComponent>() : nullptr;
    const bool bActive = Transform != nullptr && Entity.IsActive();
    const bool bDraws = Transform != nullptr && Mesh->bVisible && Mesh->Mesh.IsValid() && (bActive || bDimInactive)
        && !(IsHidden && IsHidden(Entity));
    if (!bDraws)
    {
        if (Found != nullptr)
        {
            OutRemoved.Add(*Found);
            FreeSlots.Add(*Found);
            Placed.Remove(Number);
        }
        return;
    }

    const int32 Slot = Found != nullptr ? *Found : TakeSlot();
    if (Found == nullptr)
    {
        Placed.Add(Number, Slot);
    }
    SentIn[Slot] = Gathers;

    // An entity that is off shows darkly, so it can still be found, and gives off no light
    FColor Tint = Mesh->Tint;
    float EmissiveScale = Mesh->EmissiveScale;
    if (!bActive)
    {
        Tint = FColor(static_cast<uint8>(Tint.R / 3), static_cast<uint8>(Tint.G / 3), static_cast<uint8>(Tint.B / 3), Tint.A);
        EmissiveScale = 0.0f;
    }
    FRenderMesh Drawn;
    Drawn.Mesh = Mesh->Mesh;
    Drawn.Material = Mesh->Material;
    Drawn.Transform =
        Transform->bMoved ? FTransform::Blend(Transform->PreviousWorld, Transform->World, Alpha) : Transform->World;
    Drawn.Tint = Tint;
    Drawn.bCastShadows = Mesh->bCastShadows;
    Drawn.bKeepRoundEdges = Mesh->bKeepRoundEdges;
    Drawn.EmissiveScale = EmissiveScale;
    Drawn.Cell = Mesh->Cell;
    Drawn.bMoved = Transform->bMoved;
    Drawn.Id = bOverlay ? ~Number : Number;
    Drawn.Slot = Slot;
    Drawn.PartKey = Mesh->Part.IsEmpty() ? 0 : LMeshesLibrary::GetPartKey(Mesh->Part);
    if (const CPoseComponent* const Pose = Entity.FindComponent<CPoseComponent>(); Pose != nullptr && Drawn.PartKey == 0)
    {
        Drawn.Pose = Pose->Pose;
    }
    if (const CDetailRulesComponent* const Rules = Entity.FindComponent<CDetailRulesComponent>(); Rules != nullptr && !Rules->Rules.IsEmpty())
    {
        Drawn.RulesKey = FName::FromRuntime(Rules->Rules).GetTypeHash();
    }
    OutSets.Add(Drawn);
}

int32 MMeshTracker::PlaceParticle(uint32 Emitter, uint32 Id, bool& bOutNew)
{
    const uint64 Key = static_cast<uint64>(Emitter) << 32 | Id;
    const int32* const Found = Particles.Find(Key);
    bOutNew = Found == nullptr;
    const int32 Slot = Found != nullptr ? *Found : TakeSlot();
    if (bOutNew)
    {
        Particles.Add(Key, Slot);
    }
    SentIn[Slot] = Gathers;
    return Slot;
}

void MMeshTracker::DropParticles(TArray<int32>& OutRemoved)
{
    TArray<uint64> Gone;
    for (const auto& [Key, Slot] : Particles)
    {
        if (SentIn[Slot] != Gathers)
        {
            Gone.Add(Key);
            OutRemoved.Add(Slot);
            FreeSlots.Add(Slot);
        }
    }
    for (const uint64 Key : Gone)
    {
        Particles.Remove(Key);
    }
}

int32 MMeshTracker::TakeSlot()
{
    int32 Slot = SentIn.Num();
    if (!FreeSlots.IsEmpty())
    {
        Slot = FreeSlots.Pop();
    }
    else
    {
        SentIn.Add(0);
    }
    return Slot;
}

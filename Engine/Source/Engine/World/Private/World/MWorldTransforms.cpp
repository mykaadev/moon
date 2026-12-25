#include "World/MWorld.h"

#include "Components/Data/Components.h"
#include "Profiling/Library/FTrace.h"
#include "Profiling/MTraceScope.h"
#include "Scenes/Library/FScene.h"

void MWorld::RefreshTransforms()
{
    // The next step looks for a change nobody marked: in Debug that walks every entity, too slow for each edit
    UpdateWorldTransforms(false);

    // An edit world keeps its moves marked until its next update, so a view can show what tools moved
    if (WorldType == EWorldType::Game)
    {
        SettleMovedTransforms();
    }
}

void MWorld::ShiftOrigin(const FVector& Offset)
{
    ENGINE_CHECKF(IterationDepth == 0, "The origin cannot move inside Each.");
    if (Offset == FVector::Zero())
    {
        return;
    }
    Origin += FDoubleVector::From(Offset);

    // Children move with their parents, but one whose parent has no transform hangs from nothing
    for (const auto [Handle, Transform] : Registry.view<FTransformComponent>().each())
    {
        if (!MEntity(this, ToHandle(Handle)).GetParent().HasComponent<FTransformComponent>())
        {
            Transform.Local.Location -= Offset;
        }
        Transform.PreviousWorld.Location -= Offset;
    }

    // Computed in full, not shifted, so each world transform keeps the exact bits
    for (const auto [Handle, Transform] : Registry.view<FTransformComponent>().each())
    {
        Transform.World = MEntity(this, ToHandle(Handle)).ComputeWorldTransform();
    }
    ForEachSubsystem([this, &Offset](MSubsystem& Subsystem)
    {
        Subsystem.OnOriginShifted(*this, Offset);
    });
    for (MBehavior* const Behavior : Scheduled)
    {
        if (!Behavior->bRemoved)
        {
            Behavior->OnOriginShifted(Offset);
        }
    }
}

void MWorld::KeepOriginNearCamera()
{
    // Found in place rather than copied, as this runs every frame
    const FSceneSettingsComponent* const Scene = FScene::FindSettings(*this).FindComponent<FSceneSettingsComponent>();
    if (Scene == nullptr || Scene->OriginShiftDistance <= 0.0f)
    {
        return;
    }
    const MEntity Camera = FindViewCamera();
    if (!Camera.IsValid())
    {
        return;
    }

    // To the camera, in whole meters, so locations keep round numbers
    const FVector Location = Camera.GetComponent<FTransformComponent>().World.Location;
    if (Location.Length() > Scene->OriginShiftDistance)
    {
        ShiftOrigin(FVector(FMath::Round(Location.X / 100.0f) * 100.0f, FMath::Round(Location.Y / 100.0f) * 100.0f,
            FMath::Round(Location.Z / 100.0f) * 100.0f));
    }
}

void MWorld::UpdateWorldTransforms([[maybe_unused]] bool bCheckStale)
{
    ENGINE_TRACE_SCOPE("World.Transforms");
    ++TransformPass;

    // Nothing in the pass adds to the list, so it can be walked in place, then emptied
    FChangeList& Changes = ChangeLists[TransformChanges];
    ENGINE_TRACE_COUNTER("World.TransformsChanged", Changes.Entities.Num());
    for (int32 Index = 0; Index < Changes.Entities.Num(); ++Index)
    {
        UpdateListedTransform(Changes.Entities[Index].Handle);
    }

    // The list gets its memory back, as it fills again each step
    TArray<MEntity> Done = TakeList(TransformChanges);
    Done.Clear();
    Changes.Entities = MoveTemp(Done);
#if ENGINE_BUILD_DEBUG
    const MEntity Stale = bCheckStale ? FindStaleTransform() : MEntity();
    ENGINE_CHECKF(!Stale.IsValid(), "'{}' moved without being marked as changed. Change components with EditComponent, or call MarkChanged after writing them another way.", Stale.GetName());
#endif
}

void MWorld::UpdateListedTransform(uint32 Handle)
{
    const entt::entity Entity = ToStorage(Handle);
    if (!Registry.valid(Entity))
    {
        return;
    }

    // Without a transform, only the entities under it are affected: they now hang from nothing
    const FTransformComponent* const Transform = Registry.try_get<FTransformComponent>(Entity);
    if (Transform == nullptr)
    {
        ComputeChildren(Handle);
        return;
    }
    if (Transform->Pass == TransformPass)
    {
        return;
    }

    // A listed parent above it is computed first, and takes this entity along with its subtree
    uint32 Top = Handle;
    for (const FParentComponent* Parent = Registry.try_get<FParentComponent>(Entity); Parent != nullptr && Parent->Parent.IsValid();)
    {
        const entt::entity Above = ToStorage(Parent->Parent.Handle);
        const FTransformComponent* const AboveTransform = Registry.try_get<FTransformComponent>(Above);
        if (AboveTransform == nullptr)
        {
            break;
        }
        if (IsListed(TransformChanges, Parent->Parent.Handle) && AboveTransform->Pass != TransformPass)
        {
            Top = Parent->Parent.Handle;
        }
        Parent = Registry.try_get<FParentComponent>(Above);
    }
    ComputeSubtree(Top);
}

void MWorld::ComputeSubtree(uint32 Handle)
{
    const entt::entity Entity = ToStorage(Handle);
    FTransformComponent& Transform = Registry.get<FTransformComponent>(Entity);
    Transform.Pass = TransformPass;
    const FTransform Old = Transform.World;
    const FParentComponent* const Parent = Registry.try_get<FParentComponent>(Entity);
    const FTransformComponent* const ParentTransform = Parent != nullptr && Parent->Parent.IsValid() ? Registry.try_get<FTransformComponent>(ToStorage(Parent->Parent.Handle)) : nullptr;
    if (ParentTransform == nullptr)
    {
        Transform.World = Transform.Local;
    }
    else
    {
        Transform.World = Transform.Local * (Transform.bMounted ? Transform.Mount * ParentTransform->World : ParentTransform->World);
    }

    // A moved world transform is a change for the other lists and settles at the next step
    if (Transform.World != Old || !Transform.bHasWorld)
    {
        RecordChange(entt::type_hash<FTransformComponent>::value(), Handle, TransformChanges);
        if (!Transform.bMoved)
        {
            Transform.bMoved = true;
            MovedHandles.Add(Handle);
        }
    }

    // New or teleported entities do not blend in from the origin or old place
    Transform.bLastMoveTeleported = Transform.bTeleport || (ParentTransform != nullptr && ParentTransform->Pass == TransformPass && ParentTransform->bLastMoveTeleported);
    if (Transform.bLastMoveTeleported && Transform.World != Old)
    {
        ++Transform.Teleports;
    }
    if (!Transform.bHasWorld || Transform.bLastMoveTeleported)
    {
        Transform.PreviousWorld = Transform.World;
        Transform.bHasWorld = true;
        Transform.bTeleport = false;
    }
    ComputeChildren(Handle);
}

void MWorld::ComputeChildren(uint32 Handle)
{
    if (const TArray<uint32>* const Children = ChildrenByParent.Find(Handle))
    {
        for (const uint32 Child : *Children)
        {
            if (Registry.all_of<FTransformComponent>(ToStorage(Child)))
            {
                ComputeSubtree(Child);
            }
        }
    }
}

void MWorld::SettleMovedTransforms()
{
    for (const uint32 Handle : MovedHandles)
    {
        const entt::entity Entity = ToStorage(Handle);
        if (FTransformComponent* const Transform = Registry.valid(Entity) ? Registry.try_get<FTransformComponent>(Entity) : nullptr)
        {
            Transform->PreviousWorld = Transform->World;
            Transform->bMoved = false;
        }
    }
    MovedHandles.Clear();
}

MEntity MWorld::FindStaleTransform()
{
    for (const auto [Handle, Transform] : Registry.view<FTransformComponent>().each())
    {
        const MEntity Entity(this, ToHandle(Handle));
        if (Transform.World != Entity.ComputeWorldTransform())
        {
            return Entity;
        }
    }
    return {};
}

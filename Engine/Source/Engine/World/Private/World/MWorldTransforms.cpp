#include "World/MWorld.h"

#include "Components/Data/Components.h"
#include "Profiling/Library/FTrace.h"
#include "Profiling/MTraceScope.h"
#include "Scenes/Library/FScene.h"

void MWorld::RefreshTransforms()
{
    UpdateWorldTransforms();

    // An edit world keeps its moves marked until its next update, so a view can show what tools moved
    if (Kind == EWorldKind::Game)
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

    // Children move with their parents, so only the entities at the top move. Nothing moved in
    // the universe, so no change list hears of it: each system shifts its own copies when told below
    for (const auto [Handle, Transform] : Registry.view<FTransformComponent>().each())
    {
        if (!MEntity(this, static_cast<uint32>(Handle)).GetParent().IsValid())
        {
            Transform.Local.Location -= Offset;
        }
        Transform.PreviousWorld.Location -= Offset;
    }

    // Computed in full rather than shifted, so each world transform keeps the exact bits the transform update would give
    for (const auto [Handle, Transform] : Registry.view<FTransformComponent>().each())
    {
        Transform.World = MEntity(this, static_cast<uint32>(Handle)).ComputeWorldTransform();
    }
    ForEachSubsystem([this, &Offset](const FSubsystemEntry& Entry)
        { Entry.Subsystem->OnOriginShifted(*this, Offset); });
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
    const MEntity Settings = FScene::FindSettings(*this);
    const FSceneSettingsComponent* const Scene = Settings.IsValid() ? Settings.Find<FSceneSettingsComponent>() : nullptr;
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
    const FVector Location = Camera.Get<FTransformComponent>().World.Location;
    if (Location.Length() > Scene->OriginShiftDistance)
    {
        ShiftOrigin({FMath::Round(Location.X / 100.0f) * 100.0f, FMath::Round(Location.Y / 100.0f) * 100.0f, FMath::Round(Location.Z / 100.0f) * 100.0f});
    }
}

void MWorld::UpdateWorldTransforms([[maybe_unused]] bool bCheckStale)
{
    ENGINE_TRACE_SCOPE("World.Transforms");
    ++TransformPass;

    // Nothing in the pass adds to the list, so it can be walked in place, then emptied
    const FChangeList& Changes = ChangeLists[TransformChanges];
    ENGINE_TRACE_COUNTER("World.TransformsChanged", Changes.Entities.Num());
    for (int32 Index = 0; Index < Changes.Entities.Num(); ++Index)
    {
        UpdateListedTransform(Changes.Entities[Index].Handle);
    }
    (void)TakeList(TransformChanges);
#if ENGINE_BUILD_DEBUG
    const MEntity Stale = bCheckStale ? FindStaleTransform() : MEntity{};
    ENGINE_CHECKF(!Stale.IsValid(), "'{}' moved without being marked as changed. Change components with Edit, or call MarkChanged after writing them another way.", Stale.GetName());
#endif
}

void MWorld::UpdateListedTransform(uint32 Handle)
{
    const entt::entity Entity = static_cast<entt::entity>(Handle);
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
        const entt::entity Above = static_cast<entt::entity>(Parent->Parent.Handle);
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
    const entt::entity Entity = static_cast<entt::entity>(Handle);
    FTransformComponent& Transform = Registry.get<FTransformComponent>(Entity);
    Transform.Pass = TransformPass;
    const FTransform Old = Transform.World;
    const FParentComponent* const Parent = Registry.try_get<FParentComponent>(Entity);
    const FTransformComponent* const ParentTransform = Parent != nullptr && Parent->Parent.IsValid() ? Registry.try_get<FTransformComponent>(static_cast<entt::entity>(Parent->Parent.Handle)) : nullptr;
    Transform.World = ParentTransform != nullptr ? Transform.Local * ParentTransform->World : Transform.Local;

    // A world transform that moved is a change of the transform for the other lists, and settles at the next step
    if (!(Transform.World == Old) || !Transform.bHasWorld)
    {
        RecordChange(entt::type_hash<FTransformComponent>::value(), Handle, TransformChanges);
        if (!Transform.bMoved)
        {
            Transform.bMoved = true;
            MovedHandles.Add(Handle);
        }
    }

    // A new entity does not blend in from the origin, nor a teleported one, or one whose parent teleported with it, from its old place
    Transform.bLastMoveTeleported = Transform.bTeleport || (ParentTransform != nullptr && ParentTransform->Pass == TransformPass && ParentTransform->bLastMoveTeleported);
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
            if (Registry.all_of<FTransformComponent>(static_cast<entt::entity>(Child)))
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
        const entt::entity Entity = static_cast<entt::entity>(Handle);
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
        const MEntity Entity(this, static_cast<uint32>(Handle));
        if (!(Transform.World == Entity.ComputeWorldTransform()))
        {
            return Entity;
        }
    }
    return {};
}

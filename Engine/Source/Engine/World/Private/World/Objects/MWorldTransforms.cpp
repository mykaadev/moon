#include "World/Objects/MWorld.h"

#include "Core/Profiling/Libraries/LTraceLibrary.h"
#include "Core/Profiling/Objects/MTraceScope.h"
#include "World/Components/CParentComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"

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
    Views.Shift(Offset);

    // Children move with their parents, but one whose parent has no transform hangs from nothing
    for (const auto [Handle, Transform] : Registry.view<CTransformComponent>().each())
    {
        if (!FEntity(this, ToHandle(Handle)).GetParent().HasComponent<CTransformComponent>())
        {
            Transform.Local.Location -= Offset;
        }
        Transform.PreviousWorld.Location -= Offset;
    }

    // Computed in full, not shifted, so each world transform keeps the exact bits
    for (const auto [Handle, Transform] : Registry.view<CTransformComponent>().each())
    {
        Transform.World = FEntity(this, ToHandle(Handle)).ComputeWorldTransform();
    }
    ForEachSubsystem([this, &Offset](SSubsystem& Subsystem)
    {
        Subsystem.OnOriginShifted(*this, Offset);
    });
    for (BBehavior* const Behavior : Scheduled)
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
    const CSceneSettingsComponent* const Scene = LSceneLibrary::FindSettings(*this).FindComponent<CSceneSettingsComponent>();
    if (Scene == nullptr || Scene->OriginShiftDistance <= 0.0f)
    {
        return;
    }
    const FEntity Camera = FindViewCamera();
    if (!Camera.IsValid())
    {
        return;
    }

    // To the camera, in whole meters, so locations keep round numbers
    const FVector Location = Camera.GetComponent<CTransformComponent>().World.Location;
    if (Location.Length() > Scene->OriginShiftDistance)
    {
        ShiftOrigin(FVector(LMathLibrary::Round(Location.X / 100.0f) * 100.0f, LMathLibrary::Round(Location.Y / 100.0f) * 100.0f,
            LMathLibrary::Round(Location.Z / 100.0f) * 100.0f));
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
    TArray<FEntity> Done = TakeList(TransformChanges);
    Done.Clear();
    Changes.Entities = MoveTemp(Done);
#if ENGINE_BUILD_DEBUG
    const FEntity Stale = bCheckStale ? FindStaleTransform() : FEntity();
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
    const CTransformComponent* const Transform = Registry.try_get<CTransformComponent>(Entity);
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
    for (const CParentComponent* Parent = Registry.try_get<CParentComponent>(Entity); Parent != nullptr && Parent->Parent.IsValid();)
    {
        const entt::entity Above = ToStorage(Parent->Parent.Handle);
        const CTransformComponent* const AboveTransform = Registry.try_get<CTransformComponent>(Above);
        if (AboveTransform == nullptr)
        {
            break;
        }
        if (IsListed(TransformChanges, Parent->Parent.Handle) && AboveTransform->Pass != TransformPass)
        {
            Top = Parent->Parent.Handle;
        }
        Parent = Registry.try_get<CParentComponent>(Above);
    }
    ComputeSubtree(Top);
}

void MWorld::ComputeSubtree(uint32 Handle)
{
    const entt::entity Entity = ToStorage(Handle);
    CTransformComponent& Transform = Registry.get<CTransformComponent>(Entity);
    Transform.Pass = TransformPass;
    const FTransform Old = Transform.World;
    const CParentComponent* const Parent = Registry.try_get<CParentComponent>(Entity);
    const CTransformComponent* const ParentTransform = Parent != nullptr && Parent->Parent.IsValid() ? Registry.try_get<CTransformComponent>(ToStorage(Parent->Parent.Handle)) : nullptr;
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
        RecordChange(entt::type_hash<CTransformComponent>::value(), Handle, TransformChanges);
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
            if (Registry.all_of<CTransformComponent>(ToStorage(Child)))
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
        if (CTransformComponent* const Transform = Registry.valid(Entity) ? Registry.try_get<CTransformComponent>(Entity) : nullptr)
        {
            Transform->PreviousWorld = Transform->World;
            Transform->bMoved = false;
        }
    }
    MovedHandles.Clear();
}

FEntity MWorld::FindStaleTransform()
{
    for (const auto [Handle, Transform] : Registry.view<CTransformComponent>().each())
    {
        const FEntity Entity(this, ToHandle(Handle));
        if (Transform.World != Entity.ComputeWorldTransform())
        {
            return Entity;
        }
    }
    return {};
}

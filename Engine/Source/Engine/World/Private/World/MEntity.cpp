#include "World/MWorld.h"

#include "Components/Data/Components.h"

// MEntity keeps its handle as a number, so its header needs no storage types; the number of no entity must match the storage's
static_assert(static_cast<uint32>(entt::entity(entt::null)) == 0xFFFFFFFFu);

bool MEntity::IsValid() const
{
    return World != nullptr && World->Registry.valid(static_cast<entt::entity>(Handle));
}

bool MEntity::SetParent(MEntity Parent) const
{
    ENGINE_CHECKF(IsValid(), "MEntity::SetParent was called on an invalid entity.");
    if (!Parent.IsValid())
    {
        if (Has<FParentComponent>())
        {
            Remove<FParentComponent>();
            World->MarkSubtree(Handle);
        }
        return true;
    }
    ENGINE_CHECKF(Parent.World == World, "An entity's parent must be in the same world.");

    // Walk up from the new parent; meeting this entity would make a loop
    for (MEntity Ancestor = Parent; Ancestor.IsValid(); Ancestor = Ancestor.GetParent())
    {
        if (Ancestor == *this)
        {
            return false;
        }
    }
    if (const MEntity Old = GetParent(); Old.IsValid())
    {
        World->RemoveChild(Old.Handle, Handle);
    }
    World->Registry.emplace_or_replace<FParentComponent>(static_cast<entt::entity>(Handle), FParentComponent{Parent});
    World->ChildrenByParent.FindOrAdd(Parent.Handle).Add(Handle);
    World->MarkSubtree(Handle);
    return true;
}

void MEntity::MarkChanged() const
{
    if (IsValid())
    {
        World->MarkComponents(Handle);
    }
}

MEntity MEntity::GetParent() const
{
    const FParentComponent* const Parent = Find<FParentComponent>();
    return Parent != nullptr && Parent->Parent.IsValid() ? Parent->Parent : MEntity();
}

MEntity MEntity::FindChild(FStringView Name) const
{
    if (const TArray<uint32>* const Children = World->ChildrenByParent.Find(Handle))
    {
        for (const uint32 Child : *Children)
        {
            const MEntity Entity(World, Child);
            if (Entity.GetName() == Name)
            {
                return Entity;
            }
        }
    }
    return {};
}

MEntity MEntity::FindPartChild(FStringView Part) const
{
    if (const TArray<uint32>* const Children = World->ChildrenByParent.Find(Handle))
    {
        for (const uint32 Child : *Children)
        {
            const MEntity Entity(World, Child);
            const FStaticMeshComponent* const Mesh = Entity.Find<FStaticMeshComponent>();
            if (Mesh != nullptr && Mesh->Part.Equals(Part, ECaseSensitivity::Insensitive))
            {
                return Entity;
            }
        }
    }
    return {};
}

FTransform MEntity::ComputeWorldTransform() const
{
    const FTransformComponent* const Own = Find<FTransformComponent>();
    if (Own == nullptr)
    {
        return FTransform::Identity();
    }

    // Local times the parent's world transform, multiplied in the same order as the transform update, so both give the same bits
    const MEntity Parent = GetParent();
    return Parent.IsValid() && Parent.Has<FTransformComponent>() ? Own->Local * Parent.ComputeWorldTransform() : Own->Local;
}

TArray<MEntity> MEntity::GetChildren() const
{
    TArray<MEntity> Result;
    if (const TArray<uint32>* const Children = World->ChildrenByParent.Find(Handle))
    {
        for (const uint32 Child : *Children)
        {
            Result.Add(MEntity(World, Child));
        }
    }
    return Result;
}

FStringView MEntity::GetName() const
{
    const FNameComponent* const Name = Find<FNameComponent>();
    return Name != nullptr ? Name->Name.View() : FStringView();
}

FEntityId MEntity::GetId() const
{
    const FEntityIdComponent* const Id = Find<FEntityIdComponent>();
    return Id != nullptr ? Id->Id : FEntityId();
}

bool MEntity::IsActive() const
{
    for (MEntity Current = *this; Current.IsValid(); Current = Current.GetParent())
    {
        if (Current.Has<FEntityInactiveComponent>())
        {
            return false;
        }
    }
    return IsValid();
}

void MEntity::SetActive(bool bActive) const
{
    if (bActive == IsActiveSelf() || !IsValid())
    {
        return;
    }
    if (bActive)
    {
        Remove<FEntityInactiveComponent>();
    }
    else
    {
        Add<FEntityInactiveComponent>();
    }
    World->MarkSubtree(Handle);
}

bool MEntity::IsActiveSelf() const
{
    return IsValid() && !Has<FEntityInactiveComponent>();
}

FStringView MEntity::GetFolder() const
{
    const FEntityFolderComponent* const Folder = Find<FEntityFolderComponent>();
    return Folder != nullptr ? Folder->Folder.View() : FStringView();
}

void MEntity::SetFolder(FStringView Folder) const
{
    if (Folder.IsEmpty())
    {
        Remove<FEntityFolderComponent>();
    }
    else if (Has<FEntityFolderComponent>())
    {
        Edit<FEntityFolderComponent>().Folder = FString(Folder);
    }
    else
    {
        Add<FEntityFolderComponent>({.Folder = FString(Folder)});
    }
}

void MEntity::SetId(FEntityId Id) const
{
    if (!Id.IsValid())
    {
        Remove<FEntityIdComponent>();
    }
    else if (FEntityIdComponent* const Existing = FindToEdit<FEntityIdComponent>())
    {
        World->EntitiesById.Remove(Existing->Id);
        Existing->Id = Id;
        World->EntitiesById.Add(Id, Handle);
    }
    else
    {
        Add<FEntityIdComponent>({.Id = Id});
        World->EntitiesById.Add(Id, Handle);
    }
}

void MEntity::Destroy() const
{
    if (World != nullptr)
    {
        World->DestroyEntity(*this);
    }
}

TArray<MBehavior*> MEntity::GetBehaviors() const
{
    TArray<MBehavior*> Behaviors;
    if (const FBehaviorListComponent* const List = IsValid() ? Find<FBehaviorListComponent>() : nullptr)
    {
        for (const TUniquePtr<MBehavior>& Behavior : List->Behaviors)
        {
            Behaviors.Add(Behavior.Get());
        }
    }
    return Behaviors;
}

void MEntity::RemoveBehavior(MBehavior& Behavior) const
{
    ENGINE_CHECKF(Behavior.GetEntity() == *this, "MEntity::RemoveBehavior was given a behavior of another entity.");
    World->DetachBehavior(Behavior);
    if (!World->bStepping && World->IterationDepth == 0)
    {
        World->ReleaseRemovedBehaviors();
    }
}

#include "World/MWorld.h"

#include "Components/Data/Components.h"

// MEntity stores its handle as a number so its header needs no storage types
static_assert(static_cast<uint32>(entt::entity(entt::null)) == 0xFFFFFFFFu);

bool MEntity::IsValid() const
{
    return World != nullptr && World->Registry.valid(MWorld::ToStorage(Handle));
}

bool MEntity::SetParent(MEntity Parent) const
{
    ENGINE_CHECKF(IsValid(), "MEntity::SetParent was called on an invalid entity.");

    // A parent chosen now takes the place of one that was missing when the entity was read
    if (FUnreadObjectComponent* const Unread = FindUnmarked<FUnreadObjectComponent>())
    {
        Unread->Parent = FEntityId();
    }
    if (!Parent.IsValid())
    {
        if (HasComponent<FParentComponent>())
        {
            RemoveComponent<FParentComponent>();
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
    World->LinkParent(Handle, Parent);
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
    const FParentComponent* const Parent = FindComponent<FParentComponent>();
    return Parent != nullptr && Parent->Parent.IsValid() ? Parent->Parent : MEntity();
}

template <typename PredicateType>
MEntity MEntity::FindChildBy(const PredicateType& Predicate) const
{
    const TArray<uint32>* const Children = IsValid() ? World->ChildrenByParent.Find(Handle) : nullptr;
    for (int32 Index = 0; Children != nullptr && Index < Children->Num(); ++Index)
    {
        const MEntity Child(World, (*Children)[Index]);
        if (Predicate(Child))
        {
            return Child;
        }
    }
    return {};
}

MEntity MEntity::FindChild(FStringView Name) const
{
    return FindChildBy([Name](MEntity Child)
    {
        return Child.GetName() == Name;
    });
}

MEntity MEntity::FindPartChild(FStringView Part) const
{
    const auto HasPart = [Part](MEntity Child)
    {
        const FStaticMeshComponent* const Mesh = Child.FindComponent<FStaticMeshComponent>();
        return Mesh != nullptr && Mesh->Part.Equals(Part, ECaseSensitivity::Insensitive);
    };
    return FindChildBy(HasPart);
}

FTransform MEntity::ComputeWorldTransform() const
{
    const FTransformComponent* const Own = FindComponent<FTransformComponent>();
    if (Own == nullptr)
    {
        return FTransform::Identity();
    }

    // Local times the parent's world transform, in the update's order for identical bits
    return HasSpace() ? Own->Local * ComputeSpace() : Own->Local;
}

bool MEntity::HasSpace() const
{
    const MEntity Parent = GetParent();
    return Parent.IsValid() && Parent.HasComponent<FTransformComponent>();
}

FTransform MEntity::ComputeSpace() const
{
    if (!HasSpace())
    {
        return FTransform::Identity();
    }
    const FTransformComponent* const Own = FindComponent<FTransformComponent>();
    const FTransform Above = GetParent().ComputeWorldTransform();
    return Own != nullptr && Own->bMounted ? Own->Mount * Above : Above;
}

FTransform MEntity::ComputeDrawnTransform() const
{
    const FTransformComponent* const Own = FindComponent<FTransformComponent>();
    return Own != nullptr && Own->bHasWorld ? FTransform::Blend(Own->PreviousWorld, Own->World, World->DrawnBlend)
                                            : ComputeWorldTransform();
}

void MEntity::SetWorldPlace(const FVector& Location, const FQuat& Rotation) const
{
    FTransform Place;
    Place.Location = Location;
    Place.Rotation = Rotation;
    if (HasSpace())
    {
        Place = Place.GetRelativeTo(ComputeSpace());
    }
    FTransform& Local = EditComponent<FTransformComponent>().Local;
    Local.Location = Place.Location;
    Local.Rotation = Place.Rotation;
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
    const FNameComponent* const Name = FindComponent<FNameComponent>();
    return Name != nullptr ? Name->Name.View() : FStringView();
}

void MEntity::SetName(FStringView Name) const
{
    FindOrAddComponent<FNameComponent>().Name = FString(Name);
    ++World->NameChanges;
}

FEntityId MEntity::GetId() const
{
    const FEntityIdComponent* const Id = FindComponent<FEntityIdComponent>();
    return Id != nullptr ? Id->Id : FEntityId();
}

bool MEntity::IsActive() const
{
    for (MEntity Current = *this; Current.IsValid(); Current = Current.GetParent())
    {
        if (Current.HasComponent<FEntityInactiveComponent>())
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
        RemoveComponent<FEntityInactiveComponent>();
    }
    else
    {
        AddComponent<FEntityInactiveComponent>();
    }
    World->MarkSubtree(Handle);
}

bool MEntity::IsActiveSelf() const
{
    return IsValid() && !HasComponent<FEntityInactiveComponent>();
}

FStringView MEntity::GetFolder() const
{
    const FEntityFolderComponent* const Folder = FindComponent<FEntityFolderComponent>();
    return Folder != nullptr ? Folder->Folder.View() : FStringView();
}

void MEntity::SetFolder(FStringView Folder) const
{
    if (Folder.IsEmpty())
    {
        RemoveComponent<FEntityFolderComponent>();
    }
    else
    {
        FindOrAddComponent<FEntityFolderComponent>().Folder = FString(Folder);
    }
}

void MEntity::SetId(FEntityId Id) const
{
    if (!Id.IsValid())
    {
        RemoveComponent<FEntityIdComponent>();
    }
    else
    {
        ENGINE_CHECKF(IsValid(), "MEntity::SetId was called on an invalid entity.");
        World->LinkId(Handle, Id);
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
    if (const FBehaviorListComponent* const List = FindComponent<FBehaviorListComponent>())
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
        World->ApplyPendingDestroys();
    }
}

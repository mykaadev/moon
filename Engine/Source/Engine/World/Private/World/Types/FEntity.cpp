#include "World/Objects/MWorld.h"

#include "World/Components/CEntityFolderComponent.h"
#include "World/Components/CEntityIdComponent.h"
#include "World/Components/CEntityInactiveComponent.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CParentComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Components/CUnreadObjectComponent.h"

// FEntity stores its handle as a number so its header needs no storage types
static_assert(static_cast<uint32>(entt::entity(entt::null)) == 0xFFFFFFFFu);
static_assert(TEntityMap<int32>::PlaceBits == entt::entt_traits<entt::entity>::entity_mask);

bool FEntity::IsValid() const
{
    return World != nullptr && World->Registry.valid(MWorld::ToStorage(Handle));
}

bool FEntity::SetParent(FEntity Parent) const
{
    ENGINE_CHECKF(IsValid(), "FEntity::SetParent was called on an invalid entity.");

    // A parent chosen now takes the place of one that was missing when the entity was read
    if (CUnreadObjectComponent* const Unread = FindUnmarked<CUnreadObjectComponent>())
    {
        Unread->Parent = FEntityId();
    }
    if (!Parent.IsValid())
    {
        if (HasComponent<CParentComponent>())
        {
            RemoveComponent<CParentComponent>();
            World->MarkSubtree(Handle);
        }
        return true;
    }
    ENGINE_CHECKF(Parent.World == World, "An entity's parent must be in the same world.");

    // Walk up from the new parent; meeting this entity would make a loop
    for (FEntity Ancestor = Parent; Ancestor.IsValid(); Ancestor = Ancestor.GetParent())
    {
        if (Ancestor == *this)
        {
            return false;
        }
    }
    World->LinkParent(Handle, Parent);
    return true;
}

void FEntity::MarkChanged() const
{
    if (IsValid())
    {
        World->MarkComponents(Handle);
    }
}

FEntity FEntity::GetParent() const
{
    const CParentComponent* const Parent = FindComponent<CParentComponent>();
    return Parent != nullptr && Parent->Parent.IsValid() ? Parent->Parent : FEntity();
}

template <typename PredicateType>
FEntity FEntity::FindChildBy(const PredicateType& Predicate) const
{
    const TArray<uint32>* const Children = IsValid() ? World->ChildrenByParent.Find(Handle) : nullptr;
    for (int32 Index = 0; Children != nullptr && Index < Children->Num(); ++Index)
    {
        const FEntity Child(World, (*Children)[Index]);
        if (Predicate(Child))
        {
            return Child;
        }
    }
    return {};
}

FEntity FEntity::FindChild(FStringView Name) const
{
    return FindChildBy([Name](FEntity Child)
    {
        return Child.GetName() == Name;
    });
}

FEntity FEntity::FindPartChild(FStringView Part) const
{
    const auto HasPart = [Part](FEntity Child)
    {
        const CStaticMeshComponent* const Mesh = Child.FindComponent<CStaticMeshComponent>();
        return Mesh != nullptr && Mesh->Part.Equals(Part, ECaseSensitivity::Insensitive);
    };
    return FindChildBy(HasPart);
}

FTransform FEntity::ComputeWorldTransform() const
{
    const CTransformComponent* const Own = FindComponent<CTransformComponent>();
    if (Own == nullptr)
    {
        return FTransform::Identity();
    }

    // Local times the parent's world transform, in the update's order for identical bits
    return HasSpace() ? Own->Local * ComputeSpace() : Own->Local;
}

bool FEntity::HasSpace() const
{
    const FEntity Parent = GetParent();
    return Parent.IsValid() && Parent.HasComponent<CTransformComponent>();
}

FTransform FEntity::ComputeSpace() const
{
    if (!HasSpace())
    {
        return FTransform::Identity();
    }
    const CTransformComponent* const Own = FindComponent<CTransformComponent>();
    const FTransform Above = GetParent().ComputeWorldTransform();
    return Own != nullptr && Own->bMounted ? Own->Mount * Above : Above;
}

FTransform FEntity::ComputeDrawnTransform() const
{
    const CTransformComponent* const Own = FindComponent<CTransformComponent>();
    return Own != nullptr && Own->bHasWorld ? FTransform::Blend(Own->PreviousWorld, Own->World, World->DrawnBlend)
                                            : ComputeWorldTransform();
}

void FEntity::SetWorldPlace(const FVector& Location, const FQuat& Rotation) const
{
    FTransform Place;
    Place.Location = Location;
    Place.Rotation = Rotation;
    if (HasSpace())
    {
        Place = Place.GetRelativeTo(ComputeSpace());
    }
    FTransform& Local = EditComponent<CTransformComponent>().Local;
    Local.Location = Place.Location;
    Local.Rotation = Place.Rotation;
}

TArray<FEntity> FEntity::GetChildren() const
{
    TArray<FEntity> Result;
    if (const TArray<uint32>* const Children = World->ChildrenByParent.Find(Handle))
    {
        Result.Reserve(Children->Num());
        for (const uint32 Child : *Children)
        {
            Result.Add(FEntity(World, Child));
        }
    }
    return Result;
}

FStringView FEntity::GetName() const
{
    const CNameComponent* const Name = FindComponent<CNameComponent>();
    return Name != nullptr ? Name->Name.View() : FStringView();
}

void FEntity::SetName(FStringView Name) const
{
    FindOrAddComponent<CNameComponent>().Name = FString(Name);
    ++World->NameChanges;
}

FEntityId FEntity::GetId() const
{
    const CEntityIdComponent* const Id = FindComponent<CEntityIdComponent>();
    return Id != nullptr ? Id->Id : FEntityId();
}

bool FEntity::IsActive() const
{
    // Most worlds have nothing that is switched off
    if (World == nullptr || !World->HasAny<CEntityInactiveComponent>())
    {
        return IsValid();
    }
    for (FEntity Current = *this; Current.IsValid(); Current = Current.GetParent())
    {
        if (Current.HasComponent<CEntityInactiveComponent>())
        {
            return false;
        }
    }
    return IsValid();
}

void FEntity::SetActive(bool bActive) const
{
    if (bActive == IsActiveSelf() || !IsValid())
    {
        return;
    }
    if (bActive)
    {
        RemoveComponent<CEntityInactiveComponent>();
    }
    else
    {
        AddComponent<CEntityInactiveComponent>();
    }
    World->MarkSubtree(Handle);
}

bool FEntity::IsActiveSelf() const
{
    return IsValid() && !HasComponent<CEntityInactiveComponent>();
}

FStringView FEntity::GetFolder() const
{
    const CEntityFolderComponent* const Folder = FindComponent<CEntityFolderComponent>();
    return Folder != nullptr ? Folder->Folder.View() : FStringView();
}

void FEntity::SetFolder(FStringView Folder) const
{
    if (Folder.IsEmpty())
    {
        RemoveComponent<CEntityFolderComponent>();
    }
    else
    {
        FindOrAddComponent<CEntityFolderComponent>().Folder = FString(Folder);
    }
}

void FEntity::SetId(FEntityId Id) const
{
    if (!Id.IsValid())
    {
        RemoveComponent<CEntityIdComponent>();
    }
    else
    {
        ENGINE_CHECKF(IsValid(), "FEntity::SetId was called on an invalid entity.");
        World->LinkId(Handle, Id);
    }
}

void FEntity::Destroy() const
{
    if (World != nullptr)
    {
        World->DestroyEntity(*this);
    }
}

TArray<BBehavior*> FEntity::GetBehaviors() const
{
    TArray<BBehavior*> Behaviors;
    if (const CBehaviorListComponent* const List = FindComponent<CBehaviorListComponent>())
    {
        for (const TUniquePtr<BBehavior>& Behavior : List->Behaviors)
        {
            Behaviors.Add(Behavior.Get());
        }
    }
    return Behaviors;
}

void FEntity::RemoveBehavior(BBehavior& Behavior) const
{
    ENGINE_CHECKF(Behavior.GetEntity() == *this, "FEntity::RemoveBehavior was given a behavior of another entity.");
    World->DetachBehavior(Behavior);
    if (!World->bStepping && World->IterationDepth == 0)
    {
        World->ApplyPendingDestroys();
    }
}

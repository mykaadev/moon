#include "World/MWorld.h"

#include "World/Components.h"

bool FEntity::IsValid() const
{
    return World != nullptr && World->Registry.valid(GetStorageHandle());
}

bool FEntity::SetParent(FEntity Parent) const
{
    ENGINE_CHECKF(IsValid(), "FEntity::SetParent was called on an invalid entity.");
    if (!Parent.IsValid())
    {
        Remove<FParentComponent>();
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
    World->Registry.emplace_or_replace<FParentComponent>(GetStorageHandle(), FParentComponent{Parent});
    return true;
}

FEntity FEntity::GetParent() const
{
    const FParentComponent* const Parent = Find<FParentComponent>();
    return Parent != nullptr && Parent->Parent.IsValid() ? Parent->Parent : FEntity();
}

FEntity FEntity::FindChild(FStringView Name) const
{
    FEntity Found;
    World->Each<FParentComponent>(
        [this, Name, &Found](FEntity Child, FParentComponent& Parent)
        {
            if (!Found.IsValid() && Parent.Parent == *this && Child.GetName() == Name)
            {
                Found = Child;
            }
        });
    return Found;
}

FStringView FEntity::GetName() const
{
    const FNameComponent* const Name = Find<FNameComponent>();
    return Name != nullptr ? Name->Name.View() : FStringView();
}

FEntityId FEntity::GetId() const
{
    const FEntityIdComponent* const Id = Find<FEntityIdComponent>();
    return Id != nullptr ? Id->Id : FEntityId();
}

bool FEntity::IsActive() const
{
    for (FEntity Current = *this; Current.IsValid(); Current = Current.GetParent())
    {
        if (Current.Has<FEntityInactiveComponent>())
        {
            return false;
        }
    }
    return IsValid();
}

void FEntity::SetActive(bool bActive) const
{
    if (bActive)
    {
        Remove<FEntityInactiveComponent>();
    }
    else if (!Has<FEntityInactiveComponent>())
    {
        Add<FEntityInactiveComponent>();
    }
}

bool FEntity::IsActiveSelf() const
{
    return IsValid() && !Has<FEntityInactiveComponent>();
}

FStringView FEntity::GetFolder() const
{
    const FEntityFolderComponent* const Folder = Find<FEntityFolderComponent>();
    return Folder != nullptr ? Folder->Folder.View() : FStringView();
}

void FEntity::SetFolder(FStringView Folder) const
{
    if (Folder.IsEmpty())
    {
        Remove<FEntityFolderComponent>();
    }
    else if (FEntityFolderComponent* const Existing = Find<FEntityFolderComponent>())
    {
        Existing->Folder = FString(Folder);
    }
    else
    {
        Add<FEntityFolderComponent>({.Folder = FString(Folder)});
    }
}

void FEntity::SetId(FEntityId Id) const
{
    if (!Id.IsValid())
    {
        Remove<FEntityIdComponent>();
    }
    else if (FEntityIdComponent* const Existing = Find<FEntityIdComponent>())
    {
        Existing->Id = Id;
    }
    else
    {
        Add<FEntityIdComponent>({.Id = Id});
    }
}

void FEntity::Destroy() const
{
    if (World != nullptr)
    {
        World->DestroyEntity(*this);
    }
}

TUniquePtr<MWorld> MWorld::Create()
{
    return TUniquePtr<MWorld>(new MWorld());
}

MWorld::~MWorld()
{
    Behaviours.Clear();
}

FEntity MWorld::CreateEntity(FStringView Name)
{
    const FEntity Entity(this, static_cast<uint32>(Registry.create()));
    Registry.emplace<FNameComponent>(Entity.GetStorageHandle(), FNameComponent{FString(Name)});
    return Entity;
}

FEntity MWorld::RestoreEntity(uint32 Number, FStringView Name)
{
    // The storage takes the number when its place is free, and makes a new one otherwise
    const entt::entity Wanted = static_cast<entt::entity>(Number);
    const entt::entity Made = Registry.create(Wanted);
    if (Made != Wanted)
    {
        Registry.destroy(Made);
        return {};
    }
    const FEntity Entity(this, Number);
    Registry.emplace<FNameComponent>(Made, FNameComponent{FString(Name)});
    return Entity;
}

FEntity MWorld::GetEntity(uint32 Number)
{
    const FEntity Entity(this, Number);
    return Entity.IsValid() ? Entity : FEntity();
}

void MWorld::Clear()
{
    ENGINE_CHECKF(!bStepping && IterationDepth == 0, "MWorld::Clear was called during a step.");
    TArray<FEntity> Entities;
    for (const entt::entity Handle : Registry.view<FNameComponent>())
    {
        Entities.Add(FEntity(this, static_cast<uint32>(Handle)));
    }
    for (const FEntity Entity : Entities)
    {
        DestroyNow(Entity);
    }
}

FEntity MWorld::FindById(FEntityId Id)
{
    if (!Id.IsValid())
    {
        return {};
    }
    for (const entt::entity Handle : Registry.view<FEntityIdComponent>())
    {
        if (Registry.get<FEntityIdComponent>(Handle).Id == Id)
        {
            return FEntity(this, static_cast<uint32>(Handle));
        }
    }
    return {};
}

TArray<FEntity> MWorld::GetAuthoredEntities()
{
    TArray<FEntity> Entities;
    for (const entt::entity Handle : Registry.view<FEntityIdComponent>())
    {
        Entities.Add(FEntity(this, static_cast<uint32>(Handle)));
    }
    return Entities;
}

FEntity MWorld::Find(FStringView Name)
{
    for (const entt::entity Handle : Registry.view<FNameComponent>())
    {
        if (Registry.get<FNameComponent>(Handle).Name == Name)
        {
            return FEntity(this, static_cast<uint32>(Handle));
        }
    }
    return {};
}

void MWorld::DestroyEntity(FEntity Entity)
{
    if (!Entity.IsValid() || Entity.World != this)
    {
        return;
    }
    if (bStepping || IterationDepth > 0)
    {
        PendingDestroys.AddUnique(Entity);
        return;
    }
    DestroyNow(Entity);
}

int32 MWorld::GetEntityCount() const
{
    return static_cast<int32>(Registry.view<FNameComponent>().size());
}

void MWorld::RefreshTransforms()
{
    UpdateWorldTransforms();
    for (const auto [Handle, Transform] : Registry.view<FTransformComponent>().each())
    {
        Transform.PreviousWorld = Transform.World;
    }
}

TArray<FString> MWorld::GetComponentNames(FEntity Entity) const
{
    TArray<FString> Names;
    if (!Entity.IsValid())
    {
        return Names;
    }

    // Every storage that holds the entity is one of its components; the entities' own storage is not
    for (const auto [Id, Storage] : Registry.storage())
    {
        const std::string_view TypeName = Storage.info().name();
        if (Storage.contains(Entity.GetStorageHandle()) && TypeName.find("entt::") == std::string_view::npos)
        {
            Names.Add(FString(FStringView(TypeName.data(), static_cast<int32>(TypeName.size()))));
        }
    }
    Names.Sort();
    return Names;
}

void MWorld::FixedUpdate(float FixedDeltaTime)
{
    bStepping = true;
    for (const entt::entity Handle : Registry.view<FTransformComponent>())
    {
        FTransformComponent& Transform = Registry.get<FTransformComponent>(Handle);
        Transform.PreviousWorld = Transform.World;
    }
    StartBehaviours();
    RunBehaviours(ETickGroup::PrePhysics, true, FixedDeltaTime);
    RunBehaviours(ETickGroup::Physics, true, FixedDeltaTime);
    RunBehaviours(ETickGroup::PostPhysics, true, FixedDeltaTime);
    UpdateWorldTransforms();
    RunBehaviours(ETickGroup::Late, true, FixedDeltaTime);
    bStepping = false;
    ApplyPendingDestroys();
}

void MWorld::Update(float DeltaTime)
{
    bStepping = true;
    StartBehaviours();
    RunBehaviours(ETickGroup::PrePhysics, false, DeltaTime);
    RunBehaviours(ETickGroup::Physics, false, DeltaTime);
    RunBehaviours(ETickGroup::PostPhysics, false, DeltaTime);
    UpdateWorldTransforms();
    RunBehaviours(ETickGroup::Late, false, DeltaTime);
    bStepping = false;
    ApplyPendingDestroys();
}

void MWorld::StartBehaviours()
{
    // A behaviour added by an OnStart starts in this same pass
    TArray<FBehaviourEntry>* const Lists[] = {Session != nullptr ? &Session->Subsystems : nullptr, &Behaviours};
    for (TArray<FBehaviourEntry>* const List : Lists)
    {
        for (int32 Index = 0; List != nullptr && Index < List->Num(); ++Index)
        {
            if (!(*List)[Index].bStarted)
            {
                (*List)[Index].bStarted = true;
                (*List)[Index].Behaviour->OnStart(*this);
            }
        }
    }
}

void MWorld::RunBehaviours(ETickGroup Group, bool bFixed, float DeltaTime)
{
    // The session's subsystems first, then the world's own behaviours, each in the order they were added
    TArray<FBehaviourEntry>* const Lists[] = {Session != nullptr ? &Session->Subsystems : nullptr, &Behaviours};
    for (TArray<FBehaviourEntry>* const List : Lists)
    {
        for (int32 Index = 0; List != nullptr && Index < List->Num(); ++Index)
        {
            FBehaviourEntry& Entry = (*List)[Index];
            if (Entry.Group != Group)
            {
                continue;
            }
            if (bFixed)
            {
                Entry.Behaviour->OnFixedUpdate(*this, DeltaTime);
            }
            else
            {
                Entry.Behaviour->OnUpdate(*this, DeltaTime);
            }
        }
    }
}

void MWorld::UpdateWorldTransforms()
{
    ++TransformPass;

    // A parent is computed before its children, so a chain of parents is walked once
    const auto Compute = [this](entt::entity Handle, auto& Self) -> const FTransform&
    {
        FTransformComponent& Transform = Registry.get<FTransformComponent>(Handle);
        if (Transform.Pass == TransformPass)
        {
            return Transform.World;
        }
        Transform.Pass = TransformPass;
        const FParentComponent* const Parent = Registry.try_get<FParentComponent>(Handle);
        if (Parent != nullptr && Parent->Parent.IsValid() && Parent->Parent.Has<FTransformComponent>())
        {
            Transform.World = Transform.Local * Self(Parent->Parent.GetStorageHandle(), Self);
        }
        else
        {
            Transform.World = Transform.Local;
        }

        // A new entity does not blend in from the origin, nor a teleported one from its old place
        if (!Transform.bHasWorld || Transform.bTeleport)
        {
            Transform.PreviousWorld = Transform.World;
            Transform.bHasWorld = true;
            Transform.bTeleport = false;
        }
        return Transform.World;
    };
    for (const entt::entity Handle : Registry.view<FTransformComponent>())
    {
        (void)Compute(Handle, Compute);
    }
}

void MWorld::ApplyPendingDestroys()
{
    // Destroying runs OnDestroy, which may queue more; those wait for the next step
    TArray<FEntity> Destroys = MoveTemp(PendingDestroys);
    PendingDestroys.Clear();
    for (const FEntity Entity : Destroys)
    {
        DestroyNow(Entity);
    }
}

void MWorld::DestroyNow(FEntity Entity)
{
    if (!Entity.IsValid())
    {
        return;
    }

    // Children go with their parent
    TArray<FEntity> Children;
    for (const entt::entity Handle : Registry.view<FParentComponent>())
    {
        if (Registry.get<FParentComponent>(Handle).Parent == Entity)
        {
            Children.Add(FEntity(this, static_cast<uint32>(Handle)));
        }
    }
    for (const FEntity Child : Children)
    {
        DestroyNow(Child);
    }

    Registry.destroy(Entity.GetStorageHandle());
}

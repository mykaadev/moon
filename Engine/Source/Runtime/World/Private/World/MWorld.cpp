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
        Remove<FParentComponent>();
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
    World->Registry.emplace_or_replace<FParentComponent>(static_cast<entt::entity>(Handle), FParentComponent{Parent});
    return true;
}

MEntity MEntity::GetParent() const
{
    const FParentComponent* const Parent = Find<FParentComponent>();
    return Parent != nullptr && Parent->Parent.IsValid() ? Parent->Parent : MEntity();
}

MEntity MEntity::FindChild(FStringView Name) const
{
    MEntity Found;
    World->Each<FParentComponent>(
        [this, Name, &Found](MEntity Child, FParentComponent& Parent)
        {
            if (!Found.IsValid() && Parent.Parent == *this && Child.GetName() == Name)
            {
                Found = Child;
            }
        });
    return Found;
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
    if (bActive)
    {
        Remove<FEntityInactiveComponent>();
    }
    else if (!Has<FEntityInactiveComponent>())
    {
        Add<FEntityInactiveComponent>();
    }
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
    else if (FEntityFolderComponent* const Existing = Find<FEntityFolderComponent>())
    {
        Existing->Folder = FString(Folder);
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
    else if (FEntityIdComponent* const Existing = Find<FEntityIdComponent>())
    {
        Existing->Id = Id;
    }
    else
    {
        Add<FEntityIdComponent>({.Id = Id});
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

TUniquePtr<MWorld> MWorld::Create()
{
    return TUniquePtr<MWorld>(new MWorld());
}

MWorld::~MWorld()
{
    // Behaviors see the world end; what they destroy in OnDestroy waits for a step that never comes
    bStepping = true;
    const TArray<MBehavior*> Ending = Scheduled;
    for (MBehavior* const Behavior : Ending)
    {
        DetachBehavior(*Behavior);
    }
    Scheduled.Clear();
    Removed.Clear();
    Subsystems.Clear();
}

MEntity MWorld::CreateEntity(FStringView Name)
{
    const MEntity Entity(this, static_cast<uint32>(Registry.create()));
    Registry.emplace<FNameComponent>(static_cast<entt::entity>(Entity.Handle), FNameComponent{FString(Name)});
    return Entity;
}

MEntity MWorld::RestoreEntity(uint32 Number, FStringView Name)
{
    // The storage takes the number when its place is free, and makes a new one otherwise
    const entt::entity Wanted = static_cast<entt::entity>(Number);
    const entt::entity Made = Registry.create(Wanted);
    if (Made != Wanted)
    {
        Registry.destroy(Made);
        return {};
    }
    const MEntity Entity(this, Number);
    Registry.emplace<FNameComponent>(Made, FNameComponent{FString(Name)});
    return Entity;
}

MEntity MWorld::GetEntity(uint32 Number)
{
    const MEntity Entity(this, Number);
    return Entity.IsValid() ? Entity : MEntity();
}

void MWorld::Clear()
{
    ENGINE_CHECKF(!bStepping && IterationDepth == 0, "MWorld::Clear was called during a step.");
    TArray<MEntity> Entities;
    for (const entt::entity Handle : Registry.view<FNameComponent>())
    {
        Entities.Add(MEntity(this, static_cast<uint32>(Handle)));
    }
    for (const MEntity Entity : Entities)
    {
        DestroyNow(Entity);
    }
    ReleaseRemovedBehaviors();
}

MEntity MWorld::FindById(FEntityId Id)
{
    if (!Id.IsValid())
    {
        return {};
    }
    for (const entt::entity Handle : Registry.view<FEntityIdComponent>())
    {
        if (Registry.get<FEntityIdComponent>(Handle).Id == Id)
        {
            return MEntity(this, static_cast<uint32>(Handle));
        }
    }
    return {};
}

TArray<MEntity> MWorld::GetAuthoredEntities()
{
    TArray<MEntity> Entities;
    for (const entt::entity Handle : Registry.view<FEntityIdComponent>())
    {
        Entities.Add(MEntity(this, static_cast<uint32>(Handle)));
    }
    return Entities;
}

MEntity MWorld::Find(FStringView Name)
{
    for (const entt::entity Handle : Registry.view<FNameComponent>())
    {
        if (Registry.get<FNameComponent>(Handle).Name == Name)
        {
            return MEntity(this, static_cast<uint32>(Handle));
        }
    }
    return {};
}

void MWorld::DestroyEntity(MEntity Entity)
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
    ReleaseRemovedBehaviors();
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

TArray<FString> MWorld::GetComponentNames(MEntity Entity) const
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
        if (Storage.contains(static_cast<entt::entity>(Entity.Handle)) && TypeName.find("entt::") == std::string_view::npos)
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
    StartNew();
    RunGroup(ETickGroup::PrePhysics, true, FixedDeltaTime);
    RunGroup(ETickGroup::Physics, true, FixedDeltaTime);
    RunGroup(ETickGroup::PostPhysics, true, FixedDeltaTime);
    UpdateWorldTransforms();
    RunGroup(ETickGroup::Late, true, FixedDeltaTime);
    bStepping = false;
    ApplyPendingDestroys();
}

void MWorld::Update(float DeltaTime)
{
    bStepping = true;
    StartNew();
    RunGroup(ETickGroup::PrePhysics, false, DeltaTime);
    RunGroup(ETickGroup::Physics, false, DeltaTime);
    RunGroup(ETickGroup::PostPhysics, false, DeltaTime);
    UpdateWorldTransforms();
    RunGroup(ETickGroup::Late, false, DeltaTime);
    bStepping = false;
    ApplyPendingDestroys();
}

void MWorld::StartNew()
{
    // Subsystems first: the session's, then the world's. One added by an OnStart starts in this same pass
    TArray<FSubsystemEntry>* const Lists[] = {Session != nullptr ? &Session->Subsystems : nullptr, &Subsystems};
    for (TArray<FSubsystemEntry>* const List : Lists)
    {
        for (int32 Index = 0; List != nullptr && Index < List->Num(); ++Index)
        {
            if (!(*List)[Index].bStarted)
            {
                (*List)[Index].bStarted = true;
                (*List)[Index].Subsystem->OnStart(*this);
            }
        }
    }

    // Then the behaviors, in three rounds so each sees the others set up: OnSetup, then OnEnable or
    // OnDisable, then OnStart. What these calls add goes through the same rounds in this pass
    for (int32 Seen = -1; Seen != Scheduled.Num();)
    {
        Seen = Scheduled.Num();
        for (int32 Index = 0; Index < Scheduled.Num(); ++Index)
        {
            MBehavior& Behavior = *Scheduled[Index];
            if (!Behavior.bSetUp && !Behavior.bRemoved && Behavior.Entity.IsActive())
            {
                Behavior.bSetUp = true;
                Behavior.OnSetup();
            }
        }
        for (int32 Index = 0; Index < Scheduled.Num(); ++Index)
        {
            UpdateRunning(*Scheduled[Index]);
        }
        for (int32 Index = 0; Index < Scheduled.Num(); ++Index)
        {
            MBehavior& Behavior = *Scheduled[Index];
            if (Behavior.bRunning && !Behavior.bStarted && !Behavior.bRemoved)
            {
                Behavior.bStarted = true;
                Behavior.OnStart();
            }
        }
    }
}

void MWorld::UpdateRunning(MBehavior& Behavior)
{
    const bool bShouldRun = Behavior.bSetUp && !Behavior.bRemoved && Behavior.bEnabled && Behavior.Entity.IsActive();
    if (bShouldRun != Behavior.bRunning)
    {
        Behavior.bRunning = bShouldRun;
        if (bShouldRun)
        {
            Behavior.OnEnable();
        }
        else
        {
            Behavior.OnDisable();
        }
    }
}

void MWorld::RunGroup(ETickGroup Group, bool bFixed, float DeltaTime)
{
    // The session's subsystems, then the world's, each in the order they were added
    TArray<FSubsystemEntry>* const Lists[] = {Session != nullptr ? &Session->Subsystems : nullptr, &Subsystems};
    for (TArray<FSubsystemEntry>* const List : Lists)
    {
        for (int32 Index = 0; List != nullptr && Index < List->Num(); ++Index)
        {
            FSubsystemEntry& Entry = (*List)[Index];
            if (Entry.Group != Group || !Entry.bStarted)
            {
                continue;
            }
            if (bFixed)
            {
                Entry.Subsystem->OnFixedUpdate(*this, DeltaTime);
            }
            else
            {
                Entry.Subsystem->OnUpdate(*this, DeltaTime);
            }
        }
    }

    // Then the entities' behaviors of the group, in the order they were added; those added in this step wait for the next
    const int32 Count = Scheduled.Num();
    for (int32 Index = 0; Index < Count; ++Index)
    {
        MBehavior& Behavior = *Scheduled[Index];
        if (Behavior.TickGroup != Group || !Behavior.bStarted || !Behavior.bRunning || Behavior.bRemoved || !Behavior.bEnabled || !Behavior.Entity.IsActive())
        {
            continue;
        }
        if (bFixed)
        {
            Behavior.OnFixedUpdate(DeltaTime);
        }
        else
        {
            Behavior.OnUpdate(DeltaTime);
        }
    }
}

void MWorld::AttachBehavior(MEntity Entity, TUniquePtr<MBehavior> Behavior)
{
    Behavior->Entity = Entity;
    Behavior->Serial = NextBehaviorSerial++;
    BehaviorsBySerial.Add(Behavior->Serial, Behavior.Get());
    Scheduled.Add(Behavior.Get());
    FBehaviorListComponent* List = Entity.Find<FBehaviorListComponent>();
    if (List == nullptr)
    {
        List = &Entity.Add<FBehaviorListComponent>();
    }
    List->Behaviors.Add(MoveTemp(Behavior));
}

MBehavior* MWorld::FindBehavior(uint64 Serial) const
{
    MBehavior* const* const Found = BehaviorsBySerial.Find(Serial);
    return Found != nullptr ? *Found : nullptr;
}

void MWorld::DetachBehavior(MBehavior& Behavior)
{
    if (Behavior.bRemoved)
    {
        return;
    }
    Behavior.bRemoved = true;
    BehaviorsBySerial.Remove(Behavior.Serial);

    // Off the entity first, so the calls below see it gone; the world keeps it until the step ends
    FBehaviorListComponent* const List = Behavior.Entity.IsValid() ? Behavior.Entity.Find<FBehaviorListComponent>() : nullptr;
    ENGINE_CHECKF(List != nullptr, "A behavior's entity has no list of behaviors.");
    for (int32 Index = 0; Index < List->Behaviors.Num(); ++Index)
    {
        if (List->Behaviors[Index].Get() == &Behavior)
        {
            Removed.Add(MoveTemp(List->Behaviors[Index]));
            List->Behaviors.RemoveAt(Index);
            break;
        }
    }
    if (Behavior.bRunning)
    {
        Behavior.bRunning = false;
        Behavior.OnDisable();
    }
    if (Behavior.bSetUp)
    {
        Behavior.OnDestroy();
    }
}

void MWorld::ReleaseRemovedBehaviors()
{
    if (!Removed.IsEmpty())
    {
        Scheduled.RemoveAll([](const MBehavior* Behavior) { return Behavior->bRemoved; });
        Removed.Clear();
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
            Transform.World = Transform.Local * Self(static_cast<entt::entity>(Parent->Parent.Handle), Self);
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
    TArray<MEntity> Destroys = MoveTemp(PendingDestroys);
    PendingDestroys.Clear();
    for (const MEntity Entity : Destroys)
    {
        DestroyNow(Entity);
    }
    ReleaseRemovedBehaviors();
}

void MWorld::DestroyNow(MEntity Entity)
{
    if (!Entity.IsValid())
    {
        return;
    }

    // Children go with their parent
    TArray<MEntity> Children;
    for (const entt::entity Handle : Registry.view<FParentComponent>())
    {
        if (Registry.get<FParentComponent>(Handle).Parent == Entity)
        {
            Children.Add(MEntity(this, static_cast<uint32>(Handle)));
        }
    }
    for (const MEntity Child : Children)
    {
        DestroyNow(Child);
    }

    // Its behaviors go first, in order, each seeing its entity still there. The list is found
    // again each time, because what their OnDestroy adds can move the lists in memory
    for (const FBehaviorListComponent* List = Entity.Find<FBehaviorListComponent>(); List != nullptr && !List->Behaviors.IsEmpty(); List = Entity.Find<FBehaviorListComponent>())
    {
        DetachBehavior(*List->Behaviors[0]);
    }
    if (!Entity.IsValid())
    {
        return;
    }
    Registry.destroy(static_cast<entt::entity>(Entity.Handle));
}

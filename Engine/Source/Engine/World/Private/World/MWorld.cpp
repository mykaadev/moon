#include "World/MWorld.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Profiling/Library/FTrace.h"
#include "Profiling/MTraceScope.h"
#include "Scenes/Library/FScene.h"

#include <functional>
#include <thread>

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

void MEntity::SetName(FStringView Name) const
{
    if (Has<FNameComponent>())
    {
        Edit<FNameComponent>().Name = FString(Name);
    }
    else
    {
        Add<FNameComponent>({.Name = FString(Name)});
    }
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

TAtomic<uint64> MWorld::NextSerial;

MWorld::MWorld(const MComponentRegistry* InTypes, EWorldKind InKind)
    : Types(InTypes), Kind(InKind)
{
    // The indexes follow the ids and parents that go away, however they go
    Connections.Add(Registry.on_destroy<FEntityIdComponent>().connect<&MWorld::OnIdRemoved>(*this));
    Connections.Add(Registry.on_destroy<FParentComponent>().connect<&MWorld::OnParentRemoved>(*this));

    // The transform update computes only what changed, and the next step settles only what moved
    TransformChanges = WatchChanges<FTransformComponent, FParentComponent>();
    if (Types == nullptr)
    {
        return;
    }

    // Every-world subsystems now; the others wait for the first component they are used with
    TArray<const FComponentType*> Connected;
    for (const FSubsystemType& Type : Types->GetSubsystemTypes())
    {
        if (Kind == EWorldKind::Edit && !Type.bInEditor)
        {
            continue;
        }
        if (Type.UsedWith.IsEmpty())
        {
            MakeRegisteredSubsystem(Type);
            continue;
        }
        WaitingSubsystems.Add(&Type);
        for (const FStructInfo* const Struct : Type.UsedWith)
        {
            const FComponentType* const Component = Types->FindByStruct(*Struct);
            ENGINE_CHECKF(Component != nullptr && Component->ConnectAdded != nullptr, "A subsystem is used with {}, which is not a registered component. Register it first.", Struct->Name);
            if (Component != nullptr && Component->ConnectAdded != nullptr && !Connected.Contains(Component))
            {
                Connected.Add(Component);
                Component->ConnectAdded(*this);
            }
        }
    }
}

TUniquePtr<MWorld> MWorld::Create(const MComponentRegistry* Types, EWorldKind Kind)
{
    return TUniquePtr<MWorld>(new MWorld(Types, Kind));
}

void MWorld::MakeRegisteredSubsystem(const FSubsystemType& Type)
{
    ENGINE_CHECKF(FindOwnSubsystem(Type.Key) == nullptr, "A world has one subsystem of each type.");
    NewSubsystems.Add({.Group = Type.Group, .Subsystem = Type.Create(), .Key = Type.Key, .Order = Type.Index});
}

bool MWorld::IsRegisteredSubsystem(const void* Key) const
{
    return Types != nullptr && Types->FindSubsystemType(Key) != nullptr;
}

const FSubsystemEntry* MWorld::FindOwnSubsystem(const void* Key) const
{
    for (const TArray<FSubsystemEntry>* const List : {&Subsystems, &NewSubsystems})
    {
        for (const FSubsystemEntry& Entry : *List)
        {
            if (Entry.Key == Key)
            {
                return &Entry;
            }
        }
    }
    return nullptr;
}

void MWorld::MakeSubsystemsUsedWith(const FStructInfo& Struct)
{
    for (int32 Index = 0; Index < WaitingSubsystems.Num();)
    {
        if (WaitingSubsystems[Index]->UsedWith.Contains(&Struct))
        {
            MakeRegisteredSubsystem(*WaitingSubsystems[Index]);
            WaitingSubsystems.RemoveAt(Index);
            continue;
        }
        ++Index;
    }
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
    NewSubsystems.Clear();
}

TArray<MEntity> MWorld::TakeChanges(int32 List)
{
    ENGINE_CHECKF(ChangeLists.IsValidIndex(List) && List != TransformChanges, "There is no change list {}. WatchChanges gives the numbers.", List);
    return TakeList(List);
}

TArray<MEntity> MWorld::TakeList(int32 List)
{
    FChangeList& Changes = ChangeLists[List];
    for (const MEntity Entity : Changes.Entities)
    {
        Changes.Listed[static_cast<int32>(entt::to_entity(static_cast<entt::entity>(Entity.Handle)))] = MEntity::NullHandle;
    }
    TArray<MEntity> Taken = MoveTemp(Changes.Entities);
    Changes.Entities.Clear();
    return Taken;
}

void MWorld::RecordChange(uint32 Type, uint32 Handle, int32 SkipList)
{
#if ENGINE_BUILD_DEBUG
    ENGINE_CHECKF(GetThreadKey() == OwnerThread, "A component of entity {} changed on a thread that did not make its world. Components change on the main thread only.", Handle);
#endif
    for (int32 Index = 0; Index < ChangeLists.Num(); ++Index)
    {
        if (Index != SkipList && ChangeLists[Index].Types.Contains(Type))
        {
            AddToList(Index, Handle);
        }
    }
}

void MWorld::MarkComponents(uint32 Handle)
{
    for (int32 Index = 0; Index < ChangeLists.Num(); ++Index)
    {
        for (const uint32 Type : ChangeLists[Index].Types)
        {
            const entt::sparse_set* const Storage = Registry.storage(Type);
            if (Storage != nullptr && Storage->contains(static_cast<entt::entity>(Handle)))
            {
                AddToList(Index, Handle);
                break;
            }
        }
    }
}

void MWorld::MarkSubtree(uint32 Handle)
{
    MarkComponents(Handle);
    if (const TArray<uint32>* const Children = ChildrenByParent.Find(Handle))
    {
        for (const uint32 Child : TArray<uint32>(*Children))
        {
            MarkSubtree(Child);
        }
    }
}

void MWorld::AddToList(int32 List, uint32 Handle)
{
    FChangeList& Changes = ChangeLists[List];
    const int32 Index = static_cast<int32>(entt::to_entity(static_cast<entt::entity>(Handle)));
    if (Index >= Changes.Listed.Num())
    {
        const int32 Old = Changes.Listed.Num();
        Changes.Listed.SetNum(Index + 1);
        for (int32 Fill = Old; Fill < Changes.Listed.Num(); ++Fill)
        {
            Changes.Listed[Fill] = MEntity::NullHandle;
        }
    }
    if (Changes.Listed[Index] != Handle)
    {
        Changes.Listed[Index] = Handle;
        Changes.Entities.Add(MEntity(this, Handle));
    }
}

bool MWorld::IsListed(int32 List, uint32 Handle) const
{
    const TArray<uint32>& Listed = ChangeLists[List].Listed;
    const int32 Index = static_cast<int32>(entt::to_entity(static_cast<entt::entity>(Handle)));
    return Index < Listed.Num() && Listed[Index] == Handle;
}

#if ENGINE_BUILD_DEBUG
uint64 MWorld::GetThreadKey()
{
    return static_cast<uint64>(std::hash<std::thread::id>{}(std::this_thread::get_id()));
}
#endif

MEntity MWorld::CreateEntity(FStringView Name)
{
    const MEntity Entity(this, static_cast<uint32>(Registry.create()));
    Registry.emplace<FNameComponent>(static_cast<entt::entity>(Entity.Handle), FNameComponent{FString(Name)});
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
    const uint32* const Number = Id.IsValid() ? EntitiesById.Find(Id) : nullptr;
    return Number != nullptr ? MEntity(this, *Number) : MEntity();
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

    // An edit world keeps its moves marked until its next update, so a view can show what tools moved
    if (Kind == EWorldKind::Game)
    {
        SettleMovedTransforms();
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
    ENGINE_CHECKF(Kind == EWorldKind::Game, "An Edit world does not take steps. Its tool calls EditUpdate.");
    bStepping = true;
    SettleMovedTransforms();
    StartNew();
    RunGroup(ETickGroup::PrePhysics, true, FixedDeltaTime);

    // The physics reads the world transforms of what gameplay moved just before it
    UpdateWorldTransforms(false);
    RunGroup(ETickGroup::Physics, true, FixedDeltaTime);
    RunGroup(ETickGroup::PostPhysics, true, FixedDeltaTime);
    UpdateWorldTransforms();
    RunGroup(ETickGroup::Late, true, FixedDeltaTime);
    bStepping = false;
    ApplyPendingDestroys();
}

void MWorld::Update(float DeltaTime)
{
    KeepOriginNearCamera();
    bStepping = true;
    StartNew();
    RunGroup(ETickGroup::PrePhysics, false, DeltaTime);
    UpdateWorldTransforms(false);
    RunGroup(ETickGroup::Physics, false, DeltaTime);
    RunGroup(ETickGroup::PostPhysics, false, DeltaTime);
    UpdateWorldTransforms();
    RunGroup(ETickGroup::Late, false, DeltaTime);
    bStepping = false;
    ApplyPendingDestroys();
}

MEntity MWorld::FindViewCamera()
{
    MEntity Best;
    int32 BestPriority = 0;
    Each<FCameraComponent, FTransformComponent>([&Best, &BestPriority](MEntity Entity, const FCameraComponent& Camera, const FTransformComponent&)
    {
        if (Camera.bActive && Entity.IsActive() && (!Best.IsValid() || Camera.Priority > BestPriority))
        {
            Best = Entity;
            BestPriority = Camera.Priority;
        }
    });
    return Best;
}

void MWorld::SetViewCamera(MEntity Camera)
{
    const MEntity Viewed = FindViewCamera();
    int32 Highest = 0;
    Each<FCameraComponent>([&Highest](MEntity, const FCameraComponent& Other)
    {
        Highest = FMath::Max(Highest, Other.Priority);
    });
    FCameraComponent& Lens = Camera.Edit<FCameraComponent>();
    Lens.bActive = true;
    if (Camera != Viewed)
    {
        Lens.Priority = Highest + 1;
    }
}

void MWorld::AddDebugShapes(const MDebugDraw& Debug, TArray<FDebugShape>& Out) const
{
    const TArray<FSubsystemEntry>* const Lists[] = {Session != nullptr ? &Session->Subsystems : nullptr, &Subsystems};
    for (const TArray<FSubsystemEntry>* const List : Lists)
    {
        for (int32 Index = 0; List != nullptr && Index < List->Num(); ++Index)
        {
            (*List)[Index].Subsystem->AddDebugShapes(Debug, Out);
        }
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
    TArray<FSubsystemEntry>* const Lists[] = {Session != nullptr ? &Session->Subsystems : nullptr, &Subsystems};
    for (TArray<FSubsystemEntry>* const List : Lists)
    {
        for (int32 Index = 0; List != nullptr && Index < List->Num(); ++Index)
        {
            (*List)[Index].Subsystem->OnOriginShifted(*this, Offset);
        }
    }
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

void MWorld::StartNewSubsystems()
{
    // The session's first, then the world's in run order. One added by an OnStart starts in this same pass
    while (true)
    {
        TArray<MSubsystem*> Starting;
        for (int32 Index = 0; Session != nullptr && Index < Session->Subsystems.Num(); ++Index)
        {
            if (!Session->Subsystems[Index].bStarted)
            {
                Session->Subsystems[Index].bStarted = true;
                Starting.Add(Session->Subsystems[Index].Subsystem.Get());
            }
        }

        // The new ones join the others first, so each OnStart finds all of them
        TArray<FSubsystemEntry> Joining = MoveTemp(NewSubsystems);
        NewSubsystems.Clear();
        Joining.StableSort([](const FSubsystemEntry& A, const FSubsystemEntry& B)
            { return A.Order < B.Order; });
        for (FSubsystemEntry& Entry : Joining)
        {
            int32 At = Subsystems.Num();
            while (At > 0 && Subsystems[At - 1].Order > Entry.Order)
            {
                --At;
            }
            Entry.bStarted = true;
            Starting.Add(Entry.Subsystem.Get());
            Subsystems.Insert(MoveTemp(Entry), At);
        }
        if (Starting.IsEmpty())
        {
            return;
        }
        for (MSubsystem* const Subsystem : Starting)
        {
            Subsystem->OnStart(*this);
        }
    }
}

void MWorld::EditUpdate(float DeltaTime)
{
    ENGINE_CHECKF(Kind == EWorldKind::Edit, "MWorld::EditUpdate runs only an Edit world; a game's world takes steps.");
    bStepping = true;
    StartNewSubsystems();

    // Subsystems see the world transforms of what tools changed since the last update, and only
    // those count as moved, as a step counts only its own moves
    SettleMovedTransforms();
    UpdateWorldTransforms();
    for (const ETickGroup Group : {ETickGroup::PrePhysics, ETickGroup::Physics, ETickGroup::PostPhysics, ETickGroup::Late})
    {
        // One made by the group before starts in time for this one
        if (!NewSubsystems.IsEmpty())
        {
            StartNewSubsystems();
        }
        for (int32 Index = 0; Index < Subsystems.Num(); ++Index)
        {
            if (Subsystems[Index].Group == Group)
            {
                Subsystems[Index].Subsystem->OnEditUpdate(*this, DeltaTime);
            }
        }
    }
    bStepping = false;
    ApplyPendingDestroys();
    RefreshTransforms();
}

void MWorld::StartNew()
{
    StartNewSubsystems();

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
    // A world subsystem made by the group before, such as with its first component, starts in time for this one
    if (!NewSubsystems.IsEmpty())
    {
        StartNewSubsystems();
    }

    // The session's subsystems in the order they were added, then the world's in run order
    const auto Run = [this, bFixed, DeltaTime](MSubsystem& Subsystem)
    {
        if (bFixed)
        {
            Subsystem.OnFixedUpdate(*this, DeltaTime);
        }
        else
        {
            Subsystem.OnUpdate(*this, DeltaTime);
        }
    };
    for (int32 Index = 0; Session != nullptr && Index < Session->Subsystems.Num(); ++Index)
    {
        if (Session->Subsystems[Index].Group == Group && Session->Subsystems[Index].bStarted)
        {
            Run(*Session->Subsystems[Index].Subsystem);
        }
    }
    for (int32 Index = 0; Index < Subsystems.Num(); ++Index)
    {
        if (Subsystems[Index].Group == Group)
        {
            Run(*Subsystems[Index].Subsystem);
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
    FBehaviorListComponent* List = Entity.FindUnmarked<FBehaviorListComponent>();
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
    FBehaviorListComponent* const List = Behavior.Entity.IsValid() ? Behavior.Entity.FindUnmarked<FBehaviorListComponent>() : nullptr;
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
    for (const MEntity Child : Entity.GetChildren())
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

void MWorld::OnIdRemoved(entt::registry& Storage, entt::entity Handle)
{
    // Another entity may have taken the id since
    const FEntityId Id = Storage.get<FEntityIdComponent>(Handle).Id;
    const uint32* const Number = EntitiesById.Find(Id);
    if (Number != nullptr && *Number == static_cast<uint32>(Handle))
    {
        EntitiesById.Remove(Id);
    }
}

void MWorld::OnParentRemoved(entt::registry& Storage, entt::entity Handle)
{
    const MEntity Parent = Storage.get<FParentComponent>(Handle).Parent;
    RemoveChild(Parent.Handle, static_cast<uint32>(Handle));
}

void MWorld::RemoveChild(uint32 Parent, uint32 Child)
{
    TArray<uint32>* const Children = ChildrenByParent.Find(Parent);
    if (Children == nullptr)
    {
        return;
    }
    Children->Remove(Child);
    if (Children->IsEmpty())
    {
        ChildrenByParent.Remove(Parent);
    }
}

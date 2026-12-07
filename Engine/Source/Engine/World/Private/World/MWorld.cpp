#include "World/MWorld.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"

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
        Changes.Listed[GetListIndex(Entity.Handle)] = MEntity::NullHandle;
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
    const int32 Index = GetListIndex(Handle);
    while (Changes.Listed.Num() <= Index)
    {
        Changes.Listed.Add(MEntity::NullHandle);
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
    const int32 Index = GetListIndex(Handle);
    return Index < Listed.Num() && Listed[Index] == Handle;
}

int32 MWorld::GetListIndex(uint32 Handle)
{
    return static_cast<int32>(entt::to_entity(static_cast<entt::entity>(Handle)));
}

#if ENGINE_BUILD_DEBUG
uint64 MWorld::GetThreadKey()
{
    // Each thread has its own copy of the marker, so its address names the thread
    static thread_local uint8 Marker = 0;
    return reinterpret_cast<uint64>(&Marker);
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
        const FStringView TypeName(Storage.info().name());
        if (Storage.contains(static_cast<entt::entity>(Entity.Handle)) && !TypeName.Contains("entt::"))
        {
            Names.Add(FString(TypeName));
        }
    }
    Names.Sort();
    return Names;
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
        } });
    return Best;
}

void MWorld::AddDebugShapes(const MDebugDraw& Debug, TArray<FDebugShape>& Out) const
{
    ForEachSubsystem([&Debug, &Out](const FSubsystemEntry& Entry)
        { Entry.Subsystem->AddDebugShapes(Debug, Out); });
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
        Scheduled.RemoveAll([](const MBehavior* Behavior)
            { return Behavior->bRemoved; });
        Removed.Clear();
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

#include "World/MWorld.h"

#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"

TAtomic<uint64> MWorld::NextSerial;

MWorld::MWorld(const MComponentRegistry* InTypes, EWorldType InWorldType, MSession* InSession)
    : Types(InTypes), WorldType(InWorldType), Session(InSession)
{
    if (Session == nullptr)
    {
        EmptySession = MakeUnique<MSession>();
        Session = EmptySession.Get();
    }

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
        if (Type.Scope == ESubsystemScope::Session || (WorldType == EWorldType::Edit && !Type.bInEditor))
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
            if (!Connected.Contains(Component))
            {
                Connected.Add(Component);
                Component->ConnectAdded(*this);
            }
        }
    }
}

TUniquePtr<MWorld> MWorld::Create(const MComponentRegistry* Types, EWorldType InWorldType, MSession* Session)
{
    return TUniquePtr<MWorld>(new MWorld(Types, InWorldType, Session));
}

void MWorld::MakeRegisteredSubsystem(const FSubsystemType& Type)
{
    ENGINE_CHECKF(FindOwnSubsystem(Type.Key) == nullptr, "A world has one subsystem of each type.");
    FSubsystemEntry Entry(Type.Create(), Type.Key);
    Entry.Group = Type.Group;
    Entry.Order = Type.GetOrder();
    AddNewSubsystem(MoveTemp(Entry));
}

void MWorld::AddNewSubsystem(FSubsystemEntry Entry)
{
    MSubsystem& Subsystem = *Entry.Subsystem;
    NewSubsystems.Add(MoveTemp(Entry));
    InitializeOrder.Add(&Subsystem);
    Subsystem.Initialize(*Session);
}

void MWorld::SetPaused(bool bPaused)
{
    for (const TArray<FSubsystemEntry>* const List : {&Subsystems, &NewSubsystems})
    {
        for (const FSubsystemEntry& Entry : *List)
        {
            Entry.Subsystem->OnPaused(bPaused);
        }
    }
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

    // The subsystems deinitialize in reverse order while the session still exists
    for (int32 Index = InitializeOrder.Num() - 1; Index >= 0; --Index)
    {
        InitializeOrder[Index]->Deinitialize();
    }
    InitializeOrder.Clear();
    Subsystems.Clear();
    NewSubsystems.Clear();

    // The session goes on, so its subsystems start again in the world after this one
    if (MSession* const Running = GetRunSession())
    {
        Running->ForgetStarts();
    }
}

MEntity MWorld::CreateEntity(FStringView Name)
{
    const MEntity Entity(this, ToHandle(Registry.create()));
    Registry.emplace<FNameComponent>(ToStorage(Entity.Handle), FNameComponent(FString(Name)));
    ++NameChanges;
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
        Entities.Add(MEntity(this, ToHandle(Handle)));
    }
    for (const MEntity Entity : Entities)
    {
        DestroyNow(Entity);
    }
    ApplyPendingDestroys();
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
        Entities.Add(MEntity(this, ToHandle(Handle)));
    }
    return Entities;
}

MEntity MWorld::FindEntity(FStringView Name)
{
    for (const entt::entity Handle : Registry.view<FNameComponent>())
    {
        if (Registry.get<FNameComponent>(Handle).Name == Name)
        {
            return MEntity(this, ToHandle(Handle));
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

    // Not searched for Entity: one that is queued twice is no longer valid at its second turn
    PendingDestroys.Add(Entity);
    if (!bStepping && IterationDepth == 0)
    {
        ApplyPendingDestroys();
    }
}

int32 MWorld::GetEntityCount() const
{
    return static_cast<int32>(Registry.view<FNameComponent>().size());
}

bool MWorld::IsLoading() const
{
    // One not started yet starts its work at the next step, so it counts as still loading
    bool bLoading = !NewSubsystems.IsEmpty();
    ForEachSubsystem([&bLoading](const MSubsystem& Subsystem)
    {
        bLoading = bLoading || Subsystem.IsLoading();
    });
    return bLoading;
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
        if (Storage.contains(ToStorage(Entity.Handle)) && !TypeName.Contains("entt::"))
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
    const auto Consider = [&Best, &BestPriority](MEntity Entity, const FCameraComponent& Camera, const FTransformComponent&)
    {
        if (Camera.bActive && Entity.IsActive() && (!Best.IsValid() || Camera.Priority > BestPriority))
        {
            Best = Entity;
            BestPriority = Camera.Priority;
        }
    };
    Each<FCameraComponent, FTransformComponent>(Consider);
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
    FCameraComponent& Lens = Camera.EditComponent<FCameraComponent>();
    Lens.bActive = true;
    if (Camera != Viewed)
    {
        Lens.Priority = Highest + 1;
    }
}

void MWorld::AddDebugShapes(const MDebugDraw& Debug, float Alpha, TArray<FDebugShape>& Out)
{
    ForEachSubsystem([this, &Debug, Alpha, &Out](MSubsystem& Subsystem)
    {
        Subsystem.AddDebugShapes(*this, Debug, Alpha, Out);
    });
}

void MWorld::AddToView(FSceneView& View)
{
    ForEachSubsystem([this, &View](MSubsystem& Subsystem)
    {
        Subsystem.AddToView(*this, View);
    });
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
        List = &Entity.AddComponent<FBehaviorListComponent>();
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
    FBehaviorListComponent* const List = Behavior.Entity.FindUnmarked<FBehaviorListComponent>();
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

    // As inside a step, so a loop or a destroy in these calls never frees the behavior that runs them
    const bool bWasStepping = bStepping;
    bStepping = true;
    if (Behavior.bRunning)
    {
        Behavior.bRunning = false;
        Behavior.OnDisable();
    }
    if (Behavior.bSetUp)
    {
        Behavior.OnDestroy();
    }
    bStepping = bWasStepping;
}

/** The place of the first of Behaviors, which are in the order of their serials, whose serial is not below Serial */
static int32 FindPlace(TArrayView<MBehavior* const> Behaviors, uint64 Serial)
{
    int32 Low = 0;
    int32 High = Behaviors.Num();
    while (Low < High)
    {
        const int32 Middle = (Low + High) / 2;
        if (Behaviors[Middle]->GetSerial() < Serial)
        {
            Low = Middle + 1;
        }
        else
        {
            High = Middle;
        }
    }
    return Low;
}

void MWorld::ReleaseRemovedBehaviors()
{
    if (Removed.IsEmpty())
    {
        return;
    }
    uint64 Lowest = Removed[0]->Serial;
    uint64 Highest = Lowest;
    for (const TUniquePtr<MBehavior>& Behavior : Removed)
    {
        Lowest = FMath::Min(Lowest, Behavior->Serial);
        Highest = FMath::Max(Highest, Behavior->Serial);
    }

    // Behaviors are scheduled in the order of their serials, so only those between the first and the last removed one are
    // looked at. The later ones move down unseen, which keeps one destroy quick among many behaviors
    int32 Kept = FindPlace(Scheduled, Lowest);
    const int32 Last = FindPlace(Scheduled, Highest);
    for (int32 Index = Kept; Index < Scheduled.Num(); ++Index)
    {
        if (Index > Last || !Scheduled[Index]->bRemoved)
        {
            Scheduled[Kept] = Scheduled[Index];
            ++Kept;
        }
    }
    Scheduled.SetNum(Kept);
    Removed.Clear();
}

void MWorld::ApplyPendingDestroys()
{
    // Destroying runs OnDestroy, which may queue more; those go in the next round, until none is left
    while (!PendingDestroys.IsEmpty())
    {
        const TArray<MEntity> Destroys = MoveTemp(PendingDestroys);
        for (const MEntity Entity : Destroys)
        {
            DestroyNow(Entity);
        }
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

    // Behaviors go first, in order, each seeing its entity; the list is refound each time
    for (const FBehaviorListComponent* List = Entity.FindComponent<FBehaviorListComponent>(); List != nullptr && !List->Behaviors.IsEmpty(); List = Entity.FindComponent<FBehaviorListComponent>())
    {
        DetachBehavior(*List->Behaviors[0]);
    }
    if (!Entity.IsValid())
    {
        return;
    }
    Registry.destroy(ToStorage(Entity.Handle));
}

void MWorld::OnIdRemoved(entt::registry& Storage, entt::entity Handle)
{
    // Another entity may have taken the id since
    const FEntityId Id = Storage.get<FEntityIdComponent>(Handle).Id;
    const uint32* const Number = EntitiesById.Find(Id);
    if (Number != nullptr && *Number == ToHandle(Handle))
    {
        EntitiesById.Remove(Id);
    }
}

void MWorld::OnParentRemoved(entt::registry& Storage, entt::entity Handle)
{
    const MEntity Parent = Storage.get<FParentComponent>(Handle).Parent;
    RemoveChild(Parent.Handle, ToHandle(Handle));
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

void MWorld::LinkParent(uint32 Child, MEntity Parent)
{
    if (const FParentComponent* const Old = Registry.try_get<FParentComponent>(ToStorage(Child)); Old != nullptr && Old->Parent.IsValid())
    {
        RemoveChild(Old->Parent.Handle, Child);
    }
    Registry.emplace_or_replace<FParentComponent>(ToStorage(Child), FParentComponent(Parent));
    ChildrenByParent.FindOrAdd(Parent.Handle).Add(Child);
    MarkSubtree(Child);
}

void MWorld::LinkId(uint32 Handle, FEntityId Id)
{
    if (FEntityIdComponent* const Existing = Registry.try_get<FEntityIdComponent>(ToStorage(Handle)))
    {
        EntitiesById.Remove(Existing->Id);
        Registry.patch<FEntityIdComponent>(ToStorage(Handle)).Id = Id;
    }
    else
    {
        Registry.emplace<FEntityIdComponent>(ToStorage(Handle), FEntityIdComponent(Id));
    }
    EntitiesById.Add(Id, Handle);
}

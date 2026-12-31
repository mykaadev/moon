#include "World/Objects/MWorld.h"

#include "World/Components/CCameraComponent.h"
#include "World/Components/CEntityIdComponent.h"
#include "World/Components/CEntityInactiveComponent.h"
#include "World/Components/CNameComponent.h"
#include "World/Components/CParentComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Registries/MComponentRegistry.h"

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
    Connections.Add(Registry.on_destroy<CEntityIdComponent>().connect<&MWorld::OnIdRemoved>(*this));
    Connections.Add(Registry.on_destroy<CParentComponent>().connect<&MWorld::OnParentRemoved>(*this));

    // Behaviors keep whether their entity is active until one of these changes it
    Connections.Add(Registry.on_construct<CEntityInactiveComponent>().connect<&MWorld::OnActivityChanged>(*this));
    Connections.Add(Registry.on_destroy<CEntityInactiveComponent>().connect<&MWorld::OnActivityChanged>(*this));
    Connections.Add(Registry.on_construct<CParentComponent>().connect<&MWorld::OnActivityChanged>(*this));
    Connections.Add(Registry.on_update<CParentComponent>().connect<&MWorld::OnActivityChanged>(*this));
    Connections.Add(Registry.on_destroy<CParentComponent>().connect<&MWorld::OnActivityChanged>(*this));

    // These are asked for all the time, also where the world has none
    KeepStorage<CEntityInactiveComponent>();
    KeepStorage<CNameComponent>();

    // The transform update computes only what changed, and the next step settles only what moved
    TransformChanges = WatchChanges<CTransformComponent, CParentComponent>();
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
    SSubsystem& Subsystem = *Entry.Subsystem;
    NewSubsystems.Add(MoveTemp(Entry));
    InitializeOrder.Add(&Subsystem);
    Subsystem.Initialize(*Session);
    if (ISolids* const Known = Subsystem.GetSolids())
    {
        Solids.Add(*Known);
    }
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

void MWorld::SetAway(bool bAway)
{
    for (const TArray<FSubsystemEntry>* const List : {&Subsystems, &NewSubsystems})
    {
        for (const FSubsystemEntry& Entry : *List)
        {
            Entry.Subsystem->OnAway(bAway);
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

void MWorld::NeedSubsystem(const void* Key)
{
    const int32 Index = WaitingSubsystems.IndexOfByPredicate([Key](const FSubsystemType* Type) { return Type->Key == Key; });
    if (Index != IndexNone)
    {
        MakeRegisteredSubsystem(*WaitingSubsystems[Index]);
        WaitingSubsystems.RemoveAt(Index);
    }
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
    const TArray<BBehavior*> Ending = Scheduled;
    for (BBehavior* const Behavior : Ending)
    {
        DetachBehavior(*Behavior);
    }
    Scheduled.Clear();
    for (TArray<BBehavior*>& Behaviors : Stepped)
    {
        Behaviors.Clear();
    }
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

FEntity MWorld::CreateEntity(FStringView Name)
{
    const FEntity Entity(this, ToHandle(Registry.create()));
    Registry.emplace<CNameComponent>(ToStorage(Entity.Handle), CNameComponent(FString(Name)));
    ++NameChanges;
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
    for (const entt::entity Handle : Registry.view<CNameComponent>())
    {
        Entities.Add(FEntity(this, ToHandle(Handle)));
    }
    for (const FEntity Entity : Entities)
    {
        DestroyNow(Entity);
    }
    ApplyPendingDestroys();
}

FEntity MWorld::FindById(FEntityId Id)
{
    const uint32* const Number = Id.IsValid() ? EntitiesById.Find(Id) : nullptr;
    return Number != nullptr ? FEntity(this, *Number) : FEntity();
}

TArray<FEntity> MWorld::GetAuthoredEntities()
{
    TArray<FEntity> Entities;
    for (const entt::entity Handle : Registry.view<CEntityIdComponent>())
    {
        Entities.Add(FEntity(this, ToHandle(Handle)));
    }
    return Entities;
}

FEntity MWorld::FindEntity(FStringView Name)
{
    for (const entt::entity Handle : Registry.view<CNameComponent>())
    {
        if (Registry.get<CNameComponent>(Handle).Name == Name)
        {
            return FEntity(this, ToHandle(Handle));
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

    // Not searched for Entity: one that is queued twice is no longer valid at its second turn
    PendingDestroys.Add(Entity);
    if (!bStepping && IterationDepth == 0)
    {
        ApplyPendingDestroys();
    }
}

int32 MWorld::GetEntityCount() const
{
    return static_cast<int32>(Registry.view<CNameComponent>().size());
}

bool MWorld::IsLoading() const
{
    // One not started yet starts its work at the next step, so it counts as still loading
    bool bLoading = !NewSubsystems.IsEmpty();
    ForEachSubsystem([&bLoading](const SSubsystem& Subsystem)
    {
        bLoading = bLoading || Subsystem.IsLoading();
    });
    return bLoading;
}

FEntity MWorld::FindViewCamera()
{
    FEntity Best;
    int32 BestPriority = 0;
    const auto Consider = [&Best, &BestPriority](FEntity Entity, const CCameraComponent& Camera, const CTransformComponent&)
    {
        if (Camera.bActive && Entity.IsActive() && (!Best.IsValid() || Camera.Priority > BestPriority))
        {
            Best = Entity;
            BestPriority = Camera.Priority;
        }
    };
    Each<CCameraComponent, CTransformComponent>(Consider);
    return Best;
}

void MWorld::SetViewCamera(FEntity Camera)
{
    const FEntity Viewed = FindViewCamera();
    int32 Highest = 0;
    Each<CCameraComponent>([&Highest](FEntity, const CCameraComponent& Other)
    {
        Highest = LMathLibrary::Max(Highest, Other.Priority);
    });
    CCameraComponent& Lens = Camera.EditComponent<CCameraComponent>();
    Lens.bActive = true;
    if (Camera != Viewed)
    {
        Lens.Priority = Highest + 1;
    }
}

void MWorld::AddDebugShapes(const SDebugDrawSubsystem& Debug, float Alpha, TArray<FDebugShape>& Out)
{
    ForEachSubsystem([this, &Debug, Alpha, &Out](SSubsystem& Subsystem)
    {
        Subsystem.AddDebugShapes(*this, Debug, Alpha, Out);
    });
}

void MWorld::AddToView(FSceneView& View)
{
    ForEachSubsystem([this, &View](SSubsystem& Subsystem)
    {
        Subsystem.AddToView(*this, View);
    });
}

bool MWorld::FindBounds(FEntity Entity, FVector& OutMin, FVector& OutMax)
{
    bool bFound = false;
    ForEachSubsystem([Entity, &OutMin, &OutMax, &bFound](const SSubsystem& Subsystem)
    {
        bFound = bFound || Subsystem.FindBounds(Entity, OutMin, OutMax);
    });
    return bFound;
}

void MWorld::AttachBehavior(FEntity Entity, TUniquePtr<BBehavior> Behavior, FBehaviorSteps Steps)
{
    Behavior->Entity = Entity;
    Behavior->Serial = NextBehaviorSerial++;
    BehaviorsBySerial.Add(Behavior->Serial, Behavior.Get());
    Scheduled.Add(Behavior.Get());
    if (Steps.bFixed)
    {
        GetStepped(Behavior->TickGroup, EStep::Fixed).Add(Behavior.Get());
    }
    if (Steps.bFrame)
    {
        GetStepped(Behavior->TickGroup, EStep::Frame).Add(Behavior.Get());
    }
    bBehaviorsChanged = true;
    CBehaviorListComponent* List = Entity.FindUnmarked<CBehaviorListComponent>();
    if (List == nullptr)
    {
        List = &Entity.AddComponent<CBehaviorListComponent>();
    }
    List->Behaviors.Add(MoveTemp(Behavior));
}

BBehavior* MWorld::FindBehavior(uint64 Serial) const
{
    BBehavior* const* const Found = BehaviorsBySerial.Find(Serial);
    return Found != nullptr ? *Found : nullptr;
}

void MWorld::DetachBehavior(BBehavior& Behavior)
{
    if (Behavior.bRemoved)
    {
        return;
    }
    Behavior.bRemoved = true;
    BehaviorsBySerial.Remove(Behavior.Serial);

    // Off the entity first, so the calls below see it gone; the world keeps it until the step ends
    CBehaviorListComponent* const List = Behavior.Entity.FindUnmarked<CBehaviorListComponent>();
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
static int32 FindPlace(TArrayView<BBehavior* const> Behaviors, uint64 Serial)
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
    for (const TUniquePtr<BBehavior>& Behavior : Removed)
    {
        Lowest = LMathLibrary::Min(Lowest, Behavior->Serial);
        Highest = LMathLibrary::Max(Highest, Behavior->Serial);
    }

    // Behaviors are scheduled in the order of their serials, so only those between the first and the last removed one are
    // looked at. The later ones move down unseen, which keeps one destroy quick among many behaviors
    const auto Release = [Lowest, Highest](TArray<BBehavior*>& Behaviors)
    {
        int32 Kept = FindPlace(Behaviors, Lowest);
        const int32 Last = FindPlace(Behaviors, Highest);
        for (int32 Index = Kept; Index < Behaviors.Num(); ++Index)
        {
            if (Index > Last || !Behaviors[Index]->bRemoved)
            {
                Behaviors[Kept] = Behaviors[Index];
                ++Kept;
            }
        }
        Behaviors.SetNum(Kept);
    };
    Release(Scheduled);
    for (TArray<BBehavior*>& Behaviors : Stepped)
    {
        Release(Behaviors);
    }
    Removed.Clear();
}

void MWorld::ApplyPendingDestroys()
{
    // Destroying runs OnDestroy, which may queue more; those go in the next round, until none is left
    while (!PendingDestroys.IsEmpty())
    {
        const TArray<FEntity> Destroys = MoveTemp(PendingDestroys);
        for (const FEntity Entity : Destroys)
        {
            DestroyNow(Entity);
        }
    }
    ReleaseRemovedBehaviors();
}

void MWorld::DestroyNow(FEntity Entity)
{
    if (!Entity.IsValid())
    {
        return;
    }

    // Children go with their parent
    for (const FEntity Child : Entity.GetChildren())
    {
        DestroyNow(Child);
    }

    // Behaviors go first, in order, each seeing its entity; the list is refound each time
    for (const CBehaviorListComponent* List = Entity.FindComponent<CBehaviorListComponent>(); List != nullptr && !List->Behaviors.IsEmpty(); List = Entity.FindComponent<CBehaviorListComponent>())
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
    const FEntityId Id = Storage.get<CEntityIdComponent>(Handle).Id;
    const uint32* const Number = EntitiesById.Find(Id);
    if (Number != nullptr && *Number == ToHandle(Handle))
    {
        EntitiesById.Remove(Id);
    }
}

void MWorld::OnParentRemoved(entt::registry& Storage, entt::entity Handle)
{
    const FEntity Parent = Storage.get<CParentComponent>(Handle).Parent;
    RemoveChild(Parent.Handle, ToHandle(Handle));
}

void MWorld::OnActivityChanged([[maybe_unused]] entt::registry& Storage, [[maybe_unused]] entt::entity Handle)
{
    ++ActivityChanges;
    bBehaviorsChanged = true;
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

void MWorld::LinkParent(uint32 Child, FEntity Parent)
{
    if (const CParentComponent* const Old = Registry.try_get<CParentComponent>(ToStorage(Child)); Old != nullptr && Old->Parent.IsValid())
    {
        RemoveChild(Old->Parent.Handle, Child);
    }
    Registry.emplace_or_replace<CParentComponent>(ToStorage(Child), CParentComponent(Parent));
    ChildrenByParent.FindOrAdd(Parent.Handle).Add(Child);
    MarkSubtree(Child);
}

void MWorld::LinkId(uint32 Handle, FEntityId Id)
{
    if (CEntityIdComponent* const Existing = Registry.try_get<CEntityIdComponent>(ToStorage(Handle)))
    {
        EntitiesById.Remove(Existing->Id);
        Registry.patch<CEntityIdComponent>(ToStorage(Handle)).Id = Id;
    }
    else
    {
        Registry.emplace<CEntityIdComponent>(ToStorage(Handle), CEntityIdComponent(Id));
    }
    EntitiesById.Add(Id, Handle);
}

#pragma once

#include "CoreMinimal.h"
#include "Reflection/Library/FReflection.h"
#include "World/Data/FBehaviorListComponent.h"
#include "World/Data/FSubsystemEntry.h"
#include "World/MBehavior.h"
#include "World/MEntity.h"
#include "World/MSession.h"
#include "World/MSubsystem.h"
#include "World/WorldTypes.h"

// The entity storage. Its types never appear in a function or member that games use; the
// templates below need it in the header
#include <entt/entt.hpp>

// Entities, their components and behaviors, and the scene's subsystems. The application owns
// the game's world and steps it; tests make worlds of their own:
//
//     TUniquePtr<MWorld> World = MWorld::Create();
//     MEntity Rock = World->CreateEntity("Rock");
//     Rock.AddComponent<FTransformComponent>();
//     Rock.AddBehavior<MBalloon>();
//     World->FixedUpdate(1.0f / 60.0f);
//
// A world made with the registry of types runs the registered subsystems its entities use: one
// used with a component is made when the first such component is added. With a session, the
// world initializes each of its own with that session, and a game world runs the session's too
//
//     TUniquePtr<MWorld> Game = MWorld::Create(&Types, EWorldType::Game, &Session);
//     TUniquePtr<MWorld> Edited = MWorld::Create(&Types, EWorldType::Edit, &Session);
class MWorld final
{
public: // Functions
    /**
     * An empty world of InWorldType; with Types, it makes the registered subsystems of that type, each when first needed.
     * Its own initialize with Session, or with an empty session when null; a Game world runs the session's subsystems too.
     * Both must outlive the world
     */
    [[nodiscard]] static TUniquePtr<MWorld> Create(
        const class MComponentRegistry* Types = nullptr, EWorldType InWorldType = EWorldType::Game, class MSession* Session = nullptr);

    /** Destroys the world's behaviors and subsystems, then every entity */
    ~MWorld();

    MWorld(const MWorld&) = delete;
    MWorld& operator=(const MWorld&) = delete;

    /** What the world is for: a game's world, or a tool's edit world */
    [[nodiscard]] EWorldType GetType() const { return WorldType; }

    /** A number no other world made in this run has, which tells a new world from one gone before it */
    [[nodiscard]] uint64 GetSerial() const { return WorldSerial; }

    /** Makes an entity with a name, for people and for Find */
    MEntity CreateEntity(FStringView Name);

    /** The first entity named Name, or an invalid handle */
    [[nodiscard]] MEntity FindEntity(FStringView Name);

    /** The living entity with Number (GetNumber), or an invalid handle */
    [[nodiscard]] MEntity GetEntity(uint32 Number);

    /** The entity with the lasting id Id, or an invalid handle */
    [[nodiscard]] MEntity FindById(FEntityId Id);

    /** Every entity with a lasting id, in no set order */
    [[nodiscard]] TArray<MEntity> GetAuthoredEntities();

    /** Destroys Entity and its children at the end of the current step, or at once outside a step */
    void DestroyEntity(MEntity Entity);

    /** Destroys every entity now, as a tool does before it opens another scene. Not during a step */
    void Clear();

    /** The behavior with the serial number Serial while it is on its entity, or null */
    [[nodiscard]] MBehavior* FindBehavior(uint64 Serial) const;

    /** Adds the scene subsystem SubsystemType to Group, made with Arguments, or returns the one the world already has. Not for types the registry makes */
    template <typename SubsystemType, typename... ArgumentTypes>
    SubsystemType& AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments);

    /** The subsystem of SubsystemType: the world's own, or else the session's. Null when there is none, which is the case for a registered one until its first component is added */
    template <typename SubsystemType>
    [[nodiscard]] SubsystemType* FindSubsystem() const;

    /** Tells each of the world's own subsystems, through OnPaused, that the game holds or goes on; the session's hear it from the session */
    void SetPaused(bool bPaused);

    /** Runs Function(MEntity, const ComponentTypes&...) for every entity with all the components; changes go through Entity.EditComponent, destruction waits for the step's end */
    template <typename... ComponentTypes, typename FunctionType>
    void Each(FunctionType&& Function);

    /** The number of living entities */
    [[nodiscard]] int32 GetEntityCount() const;

    /** True while a subsystem of the world or the session still makes something the picture will show */
    [[nodiscard]] bool IsLoading() const;

    /** True when an entity has a ComponentType */
    template <typename ComponentType>
    [[nodiscard]] bool HasAny() const
    {
        const entt::sparse_set* const Storage = Registry.storage(entt::type_hash<ComponentType>::value());
        return Storage != nullptr && !Storage->empty();
    }

    /** The numbers of the entities whose world transform moved since the blending last restarted, each once */
    [[nodiscard]] TArrayView<const uint32> GetMovedNumbers() const { return MovedHandles; }

    /** Brings changed world transforms up to date now, for tools that change a world outside its step; a Game world also restarts the blending */
    void RefreshTransforms();

    /** The first entity whose world transform differs from its local transforms, or an invalid entity: one written without Edit or MarkChanged */
    [[nodiscard]] MEntity FindStaleTransform();

    /**
     * Starts a change list: the entities whose components of ComponentTypes are added, edited
     * (Edit, FindOrAdd, MarkChanged) or removed, starting with every entity that has one of them
     * now. Returns the list's number, for TakeChanges. The list lives as long as the world and
     * every change pays for it, so a subsystem starts its lists once; a behavior never does
     *
     *     const int32 Meshes = World.WatchChanges<FTransformComponent, FStaticMeshComponent>();
     *     for (const MEntity Entity : World.TakeChanges(Meshes)) { ... }
     */
    template <typename... ComponentTypes>
    [[nodiscard]] int32 WatchChanges();

    /** The entities that changed since the last call on the change list List, each once in first-change order; empties the list. A handle may be invalid by now */
    [[nodiscard]] TArray<MEntity> TakeChanges(int32 List);

    /** The type names of Entity's components, such as "FSpriteComponent", sorted, for tools that list them */
    [[nodiscard]] TArray<FString> GetComponentNames(MEntity Entity) const;

    /** Takes one fixed step: starts what is new, runs each tick group (subsystems, then behaviors), then destroys what was queued */
    void FixedUpdate(float FixedDeltaTime);

    /**
     * Takes one frame of real time, in the same order, without moving the previous transforms. Blend is how far the
     * frame's picture is from the step before, 0, to the last step, 1. The application calls it
     */
    void Update(float DeltaTime, float Blend = 1.0f);

    /** Runs a frame of an Edit world between edits: starts new subsystems, runs their OnEditUpdate in group order and updates world transforms; behaviors do not run */
    void EditUpdate(float DeltaTime);

    /** The active camera with the highest priority, or an invalid handle */
    [[nodiscard]] MEntity FindViewCamera();

    /** Makes Camera the view camera: switches it on and, unless it is the view already, raises its priority above every other camera's */
    void SetViewCamera(MEntity Camera);

    /** Where the world's (0, 0, 0) is, in the universe. Locations stay small, and precise, near the origin */
    [[nodiscard]] const FDoubleVector& GetOrigin() const { return Origin; }

    /** Location, in the world, as a location in the universe */
    [[nodiscard]] FDoubleVector ToUniverse(const FVector& Location) const { return Origin + FDoubleVector::From(Location); }

    /** Location, in the universe, as a location in the world */
    [[nodiscard]] FVector FromUniverse(const FDoubleVector& Location) const { return (Location - Origin).ToVector(); }

    /** Moves the world's origin by Offset: every entity without a parent moves by -Offset, so nothing moves in the universe; subsystems and behaviors hear of it. Not inside Each */
    void ShiftOrigin(const FVector& Offset);

    /** Adds to Out the shapes that Debug shows from each subsystem of this world and of its session, placed Alpha of the way from the last step to this one; not const, as the subsystems walk its entities */
    void AddDebugShapes(const class MDebugDraw& Debug, float Alpha, TArray<struct FDebugShape>& Out);

    /** Adds to View, whose eye is set, what each subsystem of this world and of its session gives the picture, such as a sky */
    void AddToView(struct FSceneView& View);

private: // Types
    /** Which update of its subsystems and behaviors a step runs */
    enum class EStep : uint8
    {
        /** The fixed step: OnFixedUpdate */
        Fixed,

        /** The frame step, with real time: OnUpdate */
        Frame,

        /** An edit world's frame: the subsystems' OnEditUpdate, and no behaviors */
        Edit
    };

    /** The entities whose watched components changed since the list was last taken */
    struct FChangeList final
    {
        /** The component types it watches, by their storage ids */
        TArray<uint32> Types;

        /** The entities that changed, in the order they first changed */
        TArray<MEntity> Entities;

        /** By entity index: the full handle listed there, so each entity is listed once; another number when none is */
        TArray<uint32> Listed;
    };

private:
    // Handles reach the storage
    friend class MEntity;

    // A registered component type connects the signal that makes the subsystems used with it
    friend class MComponentRegistry;

    /** An empty world of InWorldType that makes the subsystems InTypes registers and runs those of InSession */
    MWorld(const class MComponentRegistry* InTypes, EWorldType InWorldType, class MSession* InSession);

    /** Takes one fixed or frame step: starts what is new, runs the tick groups, destroys what was queued */
    void RunStep(EStep Step, float DeltaTime);

    /** Runs the session's subsystems, the world's, then the entities' behaviors, of Group, for Step; an edit step runs no behaviors */
    void RunGroup(ETickGroup Group, EStep Step, float DeltaTime);

    /** Starts the subsystems that have not started; then sets up the new behaviors, runs OnEnable and OnDisable for those whose switch changed, and starts the new ones */
    void StartNew();

    /** Starts the subsystems of the session and of the world that have not started, those that an OnStart adds too; the world's new ones join the others in run order first */
    void StartNewSubsystems();

    /** Runs Function(MSubsystem&) for each started subsystem of the session, then of the world, in run order; with Group, only for those of Group. A call may add subsystems */
    template <typename FunctionType>
    void ForEachSubsystem(const FunctionType& Function, TOptional<ETickGroup> Group = {}) const;

    /** The subsystem of Entry when it started and runs in Group, or any group without one; else null */
    [[nodiscard]] static MSubsystem* GetRunning(const FSubsystemEntry& Entry, TOptional<ETickGroup> Group);

    /** The storage's handle of an entity number */
    [[nodiscard]] static entt::entity ToStorage(uint32 Handle) { return static_cast<entt::entity>(Handle); }

    /** The entity number of a storage handle */
    [[nodiscard]] static uint32 ToHandle(entt::entity Handle) { return static_cast<uint32>(Handle); }

    /** Makes the registered subsystem Type; it starts before the next tick group runs */
    void MakeRegisteredSubsystem(const struct FSubsystemType& Type);

    /** Adds Entry to the subsystems that start before the next tick group, and initializes its subsystem with the session */
    void AddNewSubsystem(FSubsystemEntry Entry);

    /** The session whose subsystems the world runs: a game world's session; null for an edit world, which only initializes with it */
    [[nodiscard]] class MSession* GetRunSession() const { return WorldType == EWorldType::Game ? Session : nullptr; }

    /** True when the world's types register the subsystem whose type key is Key */
    [[nodiscard]] bool IsRegisteredSubsystem(const void* Key) const;

    /** The world's subsystem whose type key is Key, started or not, or null */
    [[nodiscard]] const FSubsystemEntry* FindOwnSubsystem(const void* Key) const;

    /** Makes the waiting registered subsystems that are used with Struct, a component that was just added */
    void MakeSubsystemsUsedWith(const struct FStructInfo& Struct);

    /** Makes World hear when a ComponentType is first added, to make the subsystems used with it */
    template <typename ComponentType>
    static void ConnectAdded(MWorld& World)
    {
        World.Connections.Add(World.Registry.on_construct<ComponentType>().template connect<&MWorld::OnUsedComponentAdded<ComponentType>>(World));
    }

    /** Hears that a ComponentType was added, makes the subsystems used with it, then stops hearing: none waits for it anymore */
    template <typename ComponentType>
    void OnUsedComponentAdded([[maybe_unused]] entt::registry& Storage, [[maybe_unused]] entt::entity Handle)
    {
        MakeSubsystemsUsedWith(FReflection::GetStruct<ComponentType>());
        Registry.on_construct<ComponentType>().template disconnect<&MWorld::OnUsedComponentAdded<ComponentType>>(*this);
    }

    /** Runs OnEnable or OnDisable on Behavior when whether it should run changed: it is set up, on, and its entity is active */
    static void UpdateRunning(MBehavior& Behavior);

    /** Gives Entity the behavior Behavior, after its others, and schedules it */
    void AttachBehavior(MEntity Entity, TUniquePtr<MBehavior> Behavior);

    /** Takes Behavior off its entity, then runs its OnDisable and OnDestroy; the world keeps it until no step is running */
    void DetachBehavior(MBehavior& Behavior);

    /** Lets go of the behaviors that were taken off their entities */
    void ReleaseRemovedBehaviors();

    /** Destroys the entities queued for destruction */
    void ApplyPendingDestroys();

    /** Moves the origin to the view camera when the scene's settings ask for it and the camera went farther than their distance */
    void KeepOriginNearCamera();

    /** Destroys Entity and its children now */
    void DestroyNow(MEntity Entity);

    /** Takes an entity whose id goes out of the id map */
    void OnIdRemoved(entt::registry& Storage, entt::entity Handle);

    /** Takes an entity whose parent goes out of its parent's children */
    void OnParentRemoved(entt::registry& Storage, entt::entity Handle);

    /** Takes Child out of Parent's children */
    void RemoveChild(uint32 Parent, uint32 Child);

    /** Puts Child under Parent, after its other children, and marks Child's subtree as changed */
    void LinkParent(uint32 Child, MEntity Parent);

    /** Gives Handle the lasting id Id, which the id map then finds */
    void LinkId(uint32 Handle, FEntityId Id);

    /** Hears that the ComponentType of Handle was added, edited or removed, for the change lists */
    template <typename ComponentType>
    void OnWatchedChange([[maybe_unused]] entt::registry& Storage, entt::entity Handle)
    {
        RecordChange(entt::type_hash<ComponentType>::value(), ToHandle(Handle));
    }

    /** Hears of the changes of ComponentType from now on, once for the whole world */
    template <typename ComponentType>
    void Watch()
    {
        const uint32 TypeHash = entt::type_hash<ComponentType>::value();
        if (WatchedTypes.Contains(TypeHash))
        {
            return;
        }
        WatchedTypes.Add(TypeHash);
        Connections.Add(Registry.on_construct<ComponentType>().template connect<&MWorld::OnWatchedChange<ComponentType>>(*this));
        Connections.Add(Registry.on_update<ComponentType>().template connect<&MWorld::OnWatchedChange<ComponentType>>(*this));
        Connections.Add(Registry.on_destroy<ComponentType>().template connect<&MWorld::OnWatchedChange<ComponentType>>(*this));
    }

    /** Adds Handle to each change list that watches the component type Type, except SkipList. Checks that it runs on the thread that made the world */
    void RecordChange(uint32 Type, uint32 Handle, int32 SkipList = IndexNone);

    /** True when Handle, with this generation, is in the change list List now */
    [[nodiscard]] bool IsListed(int32 List, uint32 Handle) const;

    /** Brings the world transform of the listed Handle up to date, starting from its highest listed parent so that each is computed once */
    void UpdateListedTransform(uint32 Handle);

    /** Computes the world transform of Handle, which has a transform, and of every entity under it, recording those that moved */
    void ComputeSubtree(uint32 Handle);

    /** Computes the world transforms of the entities directly under Handle that have one, and of everything under them */
    void ComputeChildren(uint32 Handle);

    /** Sets the blending start of each transform that moved since the last call to where it is now */
    void SettleMovedTransforms();

    /** Computes the world transform of each entity whose transform or parent changed, and of those under it; bCheckStale also looks for unmarked changes in debug builds */
    void UpdateWorldTransforms(bool bCheckStale = true);

    /** Empties the change list List, including the world's own, and returns what it held */
    [[nodiscard]] TArray<MEntity> TakeList(int32 List);

    /** Adds Handle to each change list that watches a component it has */
    void MarkComponents(uint32 Handle);

    /** Adds Handle to the change list List, unless it is there already */
    void AddToList(int32 List, uint32 Handle);

    /** Adds to the change list List every entity that has the component type Type now, in the order they got it */
    void AddExisting(int32 List, uint32 Type);

    /** Marks the components of Handle and of every entity under it */
    void MarkSubtree(uint32 Handle);

    /** Where Handle sits in a change list's Listed array: its entity index without the generation */
    [[nodiscard]] static int32 GetListIndex(uint32 Handle);

#if ENGINE_BUILD_DEBUG
    /** A number for the thread that runs this call */
    [[nodiscard]] static uint64 GetThreadKey();
#endif

private: // Variables
    /** The serial number the next world gets */
    static TAtomic<uint64> NextSerial;

    /** This world's serial number */
    uint64 WorldSerial = NextSerial.FetchAdd(1) + 1;

    /** The change lists, by number */
    TArray<FChangeList> ChangeLists;

    /** The component types whose changes the world hears, by their storage ids */
    TArray<uint32> WatchedTypes;

#if ENGINE_BUILD_DEBUG
    /** The thread that made the world, the only one that may change its components */
    uint64 OwnerThread = GetThreadKey();
#endif

    /** The entity with each lasting id, by its number */
    TMap<FEntityId, uint32> EntitiesById;

    /** The children of each parent, by number, in the order they were put under it */
    TMap<uint32, TArray<uint32>> ChildrenByParent;

    /** The entities and their components */
    entt::registry Registry;

    /** The world's hookups to the registry's signals; after it, so they let go before it ends */
    TArray<entt::scoped_connection> Connections;

    /** The started scene subsystems, in run order: by Order, then in the order they were added */
    TArray<FSubsystemEntry> Subsystems;

    /** The scene subsystems made since the last start, which join the others before the next tick group runs */
    TArray<FSubsystemEntry> NewSubsystems;

    /** Every scene subsystem in the order it was initialized, so they deinitialize in reverse */
    TArray<MSubsystem*> InitializeOrder;

    /** The registered subsystems the world makes when a component they are used with is first added */
    TArray<const struct FSubsystemType*> WaitingSubsystems;

    /** Every entity's behaviors, in the order they were added: the order they start and run in. The entities own them */
    TArray<MBehavior*> Scheduled;

    /** Behaviors taken off their entities, kept until no step is running, so a step never sees one vanish */
    TArray<TUniquePtr<MBehavior>> Removed;

    /** The behaviors on entities, by their serial numbers */
    TMap<uint64, MBehavior*> BehaviorsBySerial;

    /** The serial number of the next behavior added */
    uint64 NextBehaviorSerial = 1;

    /** The registered types whose subsystems the world makes, or null; the application or the tool owns them */
    const class MComponentRegistry* Types = nullptr;

    /** What the world is for */
    EWorldType WorldType = EWorldType::Game;

    /** The session the world's subsystems initialize with, whose subsystems a game world runs too */
    class MSession* Session = nullptr;

    /** The empty session of a world made without one */
    TUniquePtr<class MSession> EmptySession;

    /** Entities to destroy at the end of the step */
    TArray<MEntity> PendingDestroys;

    /** Where the world's (0, 0, 0) is, in the universe */
    FDoubleVector Origin;

    /** How far this frame's picture is from the step before, 0, to the last step, 1 */
    float DrawnBlend = 1.0f;

    /** True during FixedUpdate and Update, when destruction waits */
    bool bStepping = false;

    /** How many Each loops are running, when destruction also waits */
    int32 IterationDepth = 0;

    /** A number that changes for each transform update, so each transform is computed once */
    uint64 TransformPass = 0;

    /** The change list of the transforms and parents that changed since the last transform update */
    int32 TransformChanges = IndexNone;

    /** The entities whose world transform moved since the blending last restarted, each once */
    TArray<uint32> MovedHandles;
};

template <typename ComponentType, typename... ArgumentTypes>
ComponentType& MEntity::AddComponent(ArgumentTypes&&... Arguments) const
{
    ENGINE_CHECKF(IsValid(), "MEntity::Add was called on an invalid entity.");
    ENGINE_CHECKF(!HasComponent<ComponentType>(), "The entity {} already has this component.", Handle);
    if constexpr (TIsAggregate<ComponentType>)
    {
        return World->Registry.emplace<ComponentType>(MWorld::ToStorage(Handle), ComponentType{Forward<ArgumentTypes>(Arguments)...});
    }
    else
    {
        return World->Registry.emplace<ComponentType>(MWorld::ToStorage(Handle), Forward<ArgumentTypes>(Arguments)...);
    }
}

template <typename ComponentType>
ComponentType& MEntity::AddComponent(ComponentType Value) const
{
    ENGINE_CHECKF(IsValid(), "MEntity::Add was called on an invalid entity.");
    ENGINE_CHECKF(!HasComponent<ComponentType>(), "The entity {} already has this component.", Handle);
    return World->Registry.emplace<ComponentType>(MWorld::ToStorage(Handle), MoveTemp(Value));
}

template <typename ComponentType>
const ComponentType& MEntity::GetComponent() const
{
    const ComponentType* const Component = FindComponent<ComponentType>();
    ENGINE_CHECKF(Component != nullptr, "The entity {} has no such component.", Handle);
    return *Component;
}

template <typename ComponentType>
const ComponentType* MEntity::FindComponent() const
{
    return FindUnmarked<ComponentType>();
}

template <typename ComponentType>
ComponentType* MEntity::FindUnmarked() const
{
    return IsValid() ? World->Registry.try_get<ComponentType>(MWorld::ToStorage(Handle)) : nullptr;
}

template <typename ComponentType>
ComponentType& MEntity::EditComponent() const
{
    ENGINE_CHECKF(HasComponent<ComponentType>(), "The entity {} has no such component to edit.", Handle);
    return World->Registry.patch<ComponentType>(MWorld::ToStorage(Handle));
}

template <typename ComponentType, typename FieldType>
bool MEntity::SetIfChanged(FieldType ComponentType::* Field, const FieldType& Value) const
{
    if (GetComponent<ComponentType>().*Field == Value)
    {
        return false;
    }
    EditComponent<ComponentType>().*Field = Value;
    return true;
}

template <typename ComponentType>
ComponentType* MEntity::FindComponentToEdit() const
{
    return HasComponent<ComponentType>() ? &World->Registry.patch<ComponentType>(MWorld::ToStorage(Handle)) : nullptr;
}

template <typename ComponentType>
ComponentType& MEntity::FindOrAddComponent() const
{
    ENGINE_CHECKF(IsValid(), "MEntity::FindOrAdd was called on an invalid entity.");
    if (HasComponent<ComponentType>())
    {
        return World->Registry.patch<ComponentType>(MWorld::ToStorage(Handle));
    }
    return World->Registry.emplace<ComponentType>(MWorld::ToStorage(Handle));
}

template <typename ComponentType>
bool MEntity::HasComponent() const
{
    return IsValid() && World->Registry.all_of<ComponentType>(MWorld::ToStorage(Handle));
}

template <typename ComponentType>
void MEntity::RemoveComponent() const
{
    if (IsValid())
    {
        World->Registry.remove<ComponentType>(MWorld::ToStorage(Handle));
    }
}

template <typename SubsystemType, typename... ArgumentTypes>
SubsystemType& MWorld::AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments)
{
    static_assert(TIsDerivedFrom<SubsystemType, MSubsystem>, "AddSubsystem takes a class that derives from MSubsystem; behaviors go on entities, with MEntity::AddBehavior.");
    ENGINE_CHECKF(!IsRegisteredSubsystem(&SubsystemTypeKey<SubsystemType>), "The world's types register this subsystem, so the world makes it itself. Reach it with FindSubsystem.");
    if (const FSubsystemEntry* const Existing = FindOwnSubsystem(&SubsystemTypeKey<SubsystemType>))
    {
        ENGINE_CHECKF(Existing->Group == Group, "A world has one subsystem of each type, and this one runs in another tick group.");
        return static_cast<SubsystemType&>(*Existing->Subsystem);
    }
    TUniquePtr<SubsystemType> Subsystem = MakeUnique<SubsystemType>(Forward<ArgumentTypes>(Arguments)...);
    SubsystemType& Result = *Subsystem;
    FSubsystemEntry Entry(MoveTemp(Subsystem), &SubsystemTypeKey<SubsystemType>);
    Entry.Group = Group;
    AddNewSubsystem(MoveTemp(Entry));
    return Result;
}

template <typename SubsystemType>
SubsystemType* MWorld::FindSubsystem() const
{
    if (const FSubsystemEntry* const Entry = FindOwnSubsystem(&SubsystemTypeKey<SubsystemType>))
    {
        return static_cast<SubsystemType*>(Entry->Subsystem.Get());
    }
    const MSession* const Running = GetRunSession();
    return Running != nullptr ? Running->FindSubsystem<SubsystemType>() : nullptr;
}

template <typename FunctionType>
void MWorld::ForEachSubsystem(const FunctionType& Function, TOptional<ETickGroup> Group) const
{
    // Each pass reads the lists again, as a call may add to them or change the session
    const MSession* const Running = GetRunSession();
    for (int32 Index = 0; Running != nullptr && Index < Running->Subsystems.Num(); ++Index)
    {
        if (MSubsystem* const Subsystem = GetRunning(Running->Subsystems[Index], Group))
        {
            Function(*Subsystem);
        }
    }
    for (int32 Index = 0; Index < Subsystems.Num(); ++Index)
    {
        if (MSubsystem* const Subsystem = GetRunning(Subsystems[Index], Group))
        {
            Function(*Subsystem);
        }
    }
}

template <typename... ComponentTypes, typename FunctionType>
void MWorld::Each(FunctionType&& Function)
{
    ++IterationDepth;
    for (const entt::entity Handle : Registry.view<ComponentTypes...>())
    {
        Function(MEntity(this, ToHandle(Handle)), static_cast<const ComponentTypes&>(Registry.get<ComponentTypes>(Handle))...);
    }
    --IterationDepth;

    // Outside a step, what the loop destroyed goes when the outermost loop ends
    if (IterationDepth == 0 && !bStepping)
    {
        ApplyPendingDestroys();
    }
}

template <typename... ComponentTypes>
int32 MWorld::WatchChanges()
{
    static_assert(sizeof...(ComponentTypes) > 0, "WatchChanges needs at least one component type.");
    FChangeList& List = ChangeLists.Emplace();
    (List.Types.Add(entt::type_hash<ComponentTypes>::value()), ...);
    (Watch<ComponentTypes>(), ...);
    const int32 Number = ChangeLists.Num() - 1;

    // The list starts with what is there now, so its owner needs no first pass of its own
    (AddExisting(Number, entt::type_hash<ComponentTypes>::value()), ...);
    return Number;
}

template <typename BehaviorType, typename... ArgumentTypes>
BehaviorType& MEntity::AddBehavior(ArgumentTypes&&... Arguments) const
{
    static_assert(TIsDerivedFrom<BehaviorType, MBehavior>, "AddBehavior takes a class that derives from MBehavior; managers are subsystems, added with MWorld::AddSubsystem.");
    ENGINE_CHECKF(IsValid(), "MEntity::AddBehavior was called on an invalid entity.");
    TUniquePtr<BehaviorType> Behavior = MakeUnique<BehaviorType>(Forward<ArgumentTypes>(Arguments)...);
    BehaviorType& Result = *Behavior;
    World->AttachBehavior(*this, MoveTemp(Behavior));
    return Result;
}

template <typename BehaviorType>
BehaviorType* MEntity::FindBehavior() const
{
    const FBehaviorListComponent* const List = FindComponent<FBehaviorListComponent>();
    if (List == nullptr)
    {
        return nullptr;
    }
    for (const TUniquePtr<MBehavior>& Behavior : List->Behaviors)
    {
        if (BehaviorType* const Typed = dynamic_cast<BehaviorType*>(Behavior.Get()))
        {
            return Typed;
        }
    }
    return nullptr;
}

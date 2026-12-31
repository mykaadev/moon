#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Containers/Types/TDenseMap.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Components/CBehaviorListComponent.h"
#include "World/Objects/MSession.h"
#include "World/Solids/Objects/MWorldSolids.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/FEntity.h"
#include "World/Types/FSubsystemEntry.h"
#include "World/Types/TEntityMap.h"
#include "World/Types/WorldTypes.h"
#include "World/Views/Objects/MWorldViews.h"

// The entity storage, kept out of anything games use
#include <entt/entt.hpp>

// Entities, their components and behaviors, and the scene's subsystems
class MWorld final
{
public: // Functions
    /** Makes an empty world of InWorldType; Types and Session must outlive the world */
    [[nodiscard]] static TUniquePtr<MWorld> Create(
        const class MComponentRegistry* Types = nullptr, EWorldType InWorldType = EWorldType::Game, class MSession* Session = nullptr);

    /** Destroys the world's behaviors and subsystems, then every entity */
    ~MWorld();

    MWorld(const MWorld&) = delete;
    MWorld& operator=(const MWorld&) = delete;

    /** What the world is for: a game's world, or a tool's edit world */
    [[nodiscard]] EWorldType GetType() const { return WorldType; }

    /** The registered types of components and behaviors, or null for a world made without them */
    [[nodiscard]] const class MComponentRegistry* GetComponentTypes() const { return Types; }

    /** A number no other world made in this run has, which tells a new world from one gone before it */
    [[nodiscard]] uint64 GetSerial() const { return WorldSerial; }

    /** Makes an entity with a name, for people and for Find */
    FEntity CreateEntity(FStringView Name);

    /** The first entity named Name, or an invalid handle */
    [[nodiscard]] FEntity FindEntity(FStringView Name);

    /** The living entity with Number (GetNumber), or an invalid handle */
    [[nodiscard]] FEntity GetEntity(uint32 Number);

    /** The entity with the lasting id Id, or an invalid handle */
    [[nodiscard]] FEntity FindById(FEntityId Id);

    /** Every entity with a lasting id, in no set order */
    [[nodiscard]] TArray<FEntity> GetAuthoredEntities();

    /** Destroys Entity and its children at the end of the current step, or at once outside a step */
    void DestroyEntity(FEntity Entity);

    /** Destroys every entity now, as a tool does before it opens another scene. Not during a step */
    void Clear();

    /** The behavior with the serial number Serial while it is on its entity, or null */
    [[nodiscard]] BBehavior* FindBehavior(uint64 Serial) const;

    /** Adds the world subsystem SubsystemType to Group, or returns the one already there */
    template <typename SubsystemType, typename... ArgumentTypes>
    SubsystemType& AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments);

    /** Makes the registered subsystem SubsystemType, when it still waits for the first component that it is used with: for a system that gives it
     * work with components that are only made in code */
    template <typename SubsystemType>
    void NeedSubsystem()
    {
        NeedSubsystem(&SubsystemTypeKey<SubsystemType>);
    }

    /** The subsystem of SubsystemType, the world's own or else the session's */
    template <typename SubsystemType>
    [[nodiscard]] SubsystemType* FindSubsystem() const;

    /** Tells each of the world's own subsystems through OnPaused that the game holds or goes on */
    void SetPaused(bool bPaused);

    /** Tells each of the world's own subsystems through OnAway that the program goes away or is back */
    void SetAway(bool bAway);

    /** Runs Function for every entity with all the components */
    template <typename... ComponentTypes, typename FunctionType>
    void Each(FunctionType&& Function);

    /** The number of living entities */
    [[nodiscard]] int32 GetEntityCount() const;

    /** Changes each time that an entity is made or gets another name, for code that remembers whom it found by name */
    [[nodiscard]] uint32 GetNameChanges() const { return NameChanges; }

    /** True while a subsystem of the world or the session still makes something the picture will show */
    [[nodiscard]] bool IsLoading() const;

    /** True when an entity has a ComponentType */
    template <typename ComponentType>
    [[nodiscard]] bool HasAny() const
    {
        const auto* const Storage = FindStorage<ComponentType>();
        return Storage != nullptr && !Storage->empty();
    }

    /** The numbers of the entities whose world transform moved since blending last restarted */
    [[nodiscard]] TArrayView<const uint32> GetMovedNumbers() const { return MovedHandles; }

    /** How far the picture of this frame is from the last step but one to the last */
    [[nodiscard]] float GetDrawnBlend() const { return DrawnBlend; }

    /** Brings changed world transforms up to date now, for tools that edit outside a step */
    void RefreshTransforms();

    /** The first entity whose world transform differs from its local ones, or invalid */
    [[nodiscard]] FEntity FindStaleTransform();

    /** Starts a change list for entities whose ComponentTypes were added, edited or removed */
    template <typename... ComponentTypes>
    [[nodiscard]] int32 WatchChanges();

    /** The entities that changed since the last call on change list List, each once */
    [[nodiscard]] TArray<FEntity> TakeChanges(int32 List);

    /** Puts Entity on the change list List, as a change of one of its types does */
    void AddChange(int32 List, FEntity Entity);

    /** Runs Work, and the change list List hears of nothing that it changes: for a system that writes to entities what it knows
     * already */
    template <typename WorkType>
    void ChangeQuietly(int32 List, const WorkType& Work)
    {
        const int32 Before = QuietList;
        QuietList = List;
        Work();
        QuietList = Before;
    }

    /** Takes one fixed step: starts new things, runs each tick group, then destroys queued ones */
    void FixedUpdate(float FixedDeltaTime);

    /** Takes one frame of real time; Blend is how far the picture is between steps */
    void Update(float DeltaTime, float Blend = 1.0f);

    /** Runs a frame of an Edit world between edits; behaviors do not run */
    void EditUpdate(float DeltaTime);

    /** How many seconds of frames the world ran, which waves and other pictures that move by themselves go by */
    [[nodiscard]] double GetTime() const { return Time; }

    /** The active camera with the highest priority, or an invalid handle */
    [[nodiscard]] FEntity FindViewCamera();

    /** Makes Camera the view camera, switching it on and raising its priority above every other */
    void SetViewCamera(FEntity Camera);

    /** Who looks at the world: what draws a picture of it adds itself, and what may rest unseen asks */
    [[nodiscard]] MWorldViews& GetViews() { return Views; }

    /** What is solid in the world, in 2D and in 3D */
    [[nodiscard]] const MWorldSolids& GetSolids() const { return Solids; }
    [[nodiscard]] MWorldSolids& GetSolids() { return Solids; }

    /** Where the world's (0, 0, 0) is, in the universe */
    [[nodiscard]] const FDoubleVector& GetOrigin() const { return Origin; }

    /** Location, in the world, as a location in the universe */
    [[nodiscard]] FDoubleVector ToUniverse(const FVector& Location) const { return Origin + FDoubleVector::From(Location); }

    /** Location, in the universe, as a location in the world */
    [[nodiscard]] FVector FromUniverse(const FDoubleVector& Location) const { return (Location - Origin).ToVector(); }

    /** Moves the world's origin by Offset so nothing moves in the universe; not inside Each */
    void ShiftOrigin(const FVector& Offset);

    /** Adds to Out the shapes Debug shows from each subsystem, Alpha of the way from the last step */
    void AddDebugShapes(const class SDebugDrawSubsystem& Debug, float Alpha, TArray<struct FDebugShape>& Out);

    /** Adds to View what each subsystem of this world and its session gives the picture */
    void AddToView(struct FSceneView& View);

    /** The box around what a subsystem shows of Entity, such as water or tiles; false when none shows anything of it */
    [[nodiscard]] bool FindBounds(FEntity Entity, FVector& OutMin, FVector& OutMax);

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
        TArray<FEntity> Entities;

        /** By entity index: the full handle listed there, or another number when none is */
        TArray<uint32> Listed;
    };

    /** Where the components of one type are */
    struct FKeptStorage final
    {
        /** The type, by its storage id */
        uint32 Type = 0;

        /** Its components, or null while the place is free */
        entt::sparse_set* Storage = nullptr;
    };

private:
    // Handles reach the storage
    friend class FEntity;

    // A behavior tells it that it was turned on or off
    friend class BBehavior;

    // A registered component type connects the signal that makes the subsystems used with it
    friend class MComponentRegistry;

    /** An empty world of InWorldType that makes the subsystems InTypes registers */
    MWorld(const class MComponentRegistry* InTypes, EWorldType InWorldType, class MSession* InSession);

    /** Takes one fixed or frame step: starts what is new, runs tick groups, destroys queued */
    void RunStep(EStep Step, float DeltaTime);

    /** Runs the session's subsystems, the world's, then the entities' behaviors of Group for Step */
    void RunGroup(ETickGroup Group, EStep Step, float DeltaTime);

    /** Starts unstarted subsystems, sets up new behaviors, and runs OnEnable and OnDisable */
    void StartNew();

    /** Starts the unstarted subsystems of the session and world, including those OnStart adds */
    void StartNewSubsystems();

    /** Runs Function for each started subsystem of the session, then the world, in run order */
    template <typename FunctionType>
    void ForEachSubsystem(const FunctionType& Function, TOptional<ETickGroup> Group = {}) const;

    /** The subsystem of Entry when it started and runs in Group, or any group without one; else null */
    [[nodiscard]] static SSubsystem* GetRunning(const FSubsystemEntry& Entry, TOptional<ETickGroup> Group);

    /** The storage's handle of an entity number */
    [[nodiscard]] static entt::entity ToStorage(uint32 Handle) { return static_cast<entt::entity>(Handle); }

    /** The entity number of a storage handle */
    [[nodiscard]] static uint32 ToHandle(entt::entity Handle) { return static_cast<uint32>(Handle); }

    /** The place of ComponentType in KeptStorages. Two types can have the same one, which then belongs to the last one kept */
    template <typename ComponentType>
    [[nodiscard]] static constexpr int32 GetKeptPlace()
    {
        return static_cast<int32>(entt::type_hash<ComponentType>::value() % static_cast<uint32>(KeptCount));
    }

    /** The components of ComponentType, or null when the world never had one. Any thread may ask while no component is added */
    template <typename ComponentType>
    [[nodiscard]] entt::storage_for_t<ComponentType>* FindStorage() const
    {
        const FKeptStorage& Kept = KeptStorages[GetKeptPlace<ComponentType>()];
        if (Kept.Storage != nullptr && Kept.Type == entt::type_hash<ComponentType>::value()) [[likely]]
        {
            return static_cast<entt::storage_for_t<ComponentType>*>(Kept.Storage);
        }
        return const_cast<entt::storage_for_t<ComponentType>*>(Registry.storage<ComponentType>());
    }

    /** The components of ComponentType, which FindStorage finds at once from now on */
    template <typename ComponentType>
    entt::storage_for_t<ComponentType>& KeepStorage()
    {
        entt::storage_for_t<ComponentType>& Storage = Registry.storage<ComponentType>();
        FKeptStorage& Kept = KeptStorages[GetKeptPlace<ComponentType>()];
        if (Kept.Storage != &Storage)
        {
            Kept.Type = entt::type_hash<ComponentType>::value();
            Kept.Storage = &Storage;
        }
        return Storage;
    }

    /** Makes the registered subsystem Type; it starts before the next tick group runs */
    void MakeRegisteredSubsystem(const struct FSubsystemType& Type);

    /** Adds Entry to the subsystems that start before the next tick group and initializes it */
    void AddNewSubsystem(FSubsystemEntry Entry);

    /** The session whose subsystems the world runs; null for an edit world */
    [[nodiscard]] class MSession* GetRunSession() const { return WorldType == EWorldType::Game ? Session : nullptr; }

    /** True when the world's types register the subsystem whose type key is Key */
    [[nodiscard]] bool IsRegisteredSubsystem(const void* Key) const;

    /** The world's subsystem whose type key is Key, started or not, or null */
    [[nodiscard]] const FSubsystemEntry* FindOwnSubsystem(const void* Key) const;

    /** Makes the registered subsystem whose type key is Key when it still waits */
    void NeedSubsystem(const void* Key);

    /** Makes the waiting registered subsystems that are used with Struct */
    void MakeSubsystemsUsedWith(const struct FStructInfo& Struct);

    /** Makes World hear when a ComponentType is first added, to make the subsystems used with it */
    template <typename ComponentType>
    static void ConnectAdded(MWorld& World)
    {
        World.Connections.Add(World.Registry.on_construct<ComponentType>().template connect<&MWorld::OnUsedComponentAdded<ComponentType>>(World));
    }

    /** Makes the subsystems used with ComponentType when it is first added, then stops listening */
    template <typename ComponentType>
    void OnUsedComponentAdded([[maybe_unused]] entt::registry& Storage, [[maybe_unused]] entt::entity Handle)
    {
        MakeSubsystemsUsedWith(LReflectionLibrary::GetStruct<ComponentType>());
        Registry.on_construct<ComponentType>().template disconnect<&MWorld::OnUsedComponentAdded<ComponentType>>(*this);
    }

    /** Runs OnEnable or OnDisable on Behavior when whether it should run changed */
    void UpdateRunning(BBehavior& Behavior);

    /** True when Behavior's entity and all above it are active; walks up only after something changed that */
    [[nodiscard]] bool IsEntityActive(BBehavior& Behavior) const;

    /** Hears that an entity was made active or inactive, or got or lost a parent */
    void OnActivityChanged(entt::registry& Storage, entt::entity Handle);

    /** Which steps a behavior does something in */
    struct FBehaviorSteps final
    {
        /** True when it has an OnFixedUpdate of its own */
        bool bFixed = true;

        /** True when it has an OnUpdate of its own */
        bool bFrame = true;
    };

    /** The steps that BehaviorType does something in, which its functions tell */
    template <typename BehaviorType>
    [[nodiscard]] static constexpr FBehaviorSteps GetSteps()
    {
        // A function that the type did not write is still one of BBehavior
        FBehaviorSteps Steps;
        Steps.bFixed = !requires { requires std::is_same_v<decltype(&BehaviorType::OnFixedUpdate), void (BBehavior::*)(float)>; };
        Steps.bFrame = !requires { requires std::is_same_v<decltype(&BehaviorType::OnUpdate), void (BBehavior::*)(float)>; };
        return Steps;
    }

    /** The behaviors that do something in Group in a step Step, which is a fixed step or a frame */
    [[nodiscard]] TArray<BBehavior*>& GetStepped(ETickGroup Group, EStep Step) { return Stepped[static_cast<int32>(Group) * 2 + (Step == EStep::Fixed ? 0 : 1)]; }

    /** Gives Entity the behavior Behavior, after its others, and schedules it for Steps */
    void AttachBehavior(FEntity Entity, TUniquePtr<BBehavior> Behavior, FBehaviorSteps Steps);

    /** Takes Behavior off its entity and runs OnDisable and OnDestroy */
    void DetachBehavior(BBehavior& Behavior);

    /** Lets go of the behaviors that were taken off their entities */
    void ReleaseRemovedBehaviors();

    /** Destroys the entities queued for destruction */
    void ApplyPendingDestroys();

    /** Moves the origin to the view camera when the scene settings ask and it went too far */
    void KeepOriginNearCamera();

    /** Destroys Entity and its children now */
    void DestroyNow(FEntity Entity);

    /** Takes an entity whose id goes out of the id map */
    void OnIdRemoved(entt::registry& Storage, entt::entity Handle);

    /** Takes an entity whose parent goes out of its parent's children */
    void OnParentRemoved(entt::registry& Storage, entt::entity Handle);

    /** Takes Child out of Parent's children */
    void RemoveChild(uint32 Parent, uint32 Child);

    /** Puts Child under Parent, after its other children, and marks Child's subtree as changed */
    void LinkParent(uint32 Child, FEntity Parent);

    /** Gives Handle the lasting id Id, which the id map then finds */
    void LinkId(uint32 Handle, FEntityId Id);

    /** Hears that the ComponentType of Handle was added, edited or removed, for the change lists */
    template <typename ComponentType>
    void OnWatchedChange([[maybe_unused]] entt::registry& Storage, entt::entity Handle)
    {
        RecordChange(entt::type_hash<ComponentType>::value(), ToHandle(Handle));
    }

    /** Tells the change list List of the changes of ComponentType from now on */
    template <typename ComponentType>
    void Watch(int32 List)
    {
        KeepStorage<ComponentType>();
        TArray<int32>& Lists = Watchers.FindOrAdd(entt::type_hash<ComponentType>::value());
        Lists.AddUnique(List);
        if (Lists.Num() > 1)
        {
            return;
        }
        Connections.Add(Registry.on_construct<ComponentType>().template connect<&MWorld::OnWatchedChange<ComponentType>>(*this));
        Connections.Add(Registry.on_update<ComponentType>().template connect<&MWorld::OnWatchedChange<ComponentType>>(*this));
        Connections.Add(Registry.on_destroy<ComponentType>().template connect<&MWorld::OnWatchedChange<ComponentType>>(*this));
    }

    /** Adds Handle to each change list watching the component type Type, except SkipList */
    void RecordChange(uint32 Type, uint32 Handle, int32 SkipList = IndexNone);

    /** True when Handle, with this generation, is in the change list List now */
    [[nodiscard]] bool IsListed(int32 List, uint32 Handle) const;

    /** Brings the listed Handle's world transform up to date, from its highest listed parent */
    void UpdateListedTransform(uint32 Handle);

    /** Computes the world transform of Handle and everything under it, recording those that moved */
    void ComputeSubtree(uint32 Handle);

    /** Computes the world transforms of the entities under Handle and everything under them */
    void ComputeChildren(uint32 Handle);

    /** Sets the blending start of each transform that moved since the last call to where it is now */
    void SettleMovedTransforms();

    /** Updates the world transform of each entity whose transform or parent changed */
    void UpdateWorldTransforms(bool bCheckStale = true);

    /** Empties the change list List, including the world's own, and returns what it held */
    [[nodiscard]] TArray<FEntity> TakeList(int32 List);

    /** Adds Handle to each change list that watches a component it has */
    void MarkComponents(uint32 Handle);

    /** Adds Handle to the change list List, unless it is there already */
    void AddToList(int32 List, uint32 Handle);

    /** Adds to the change list List every entity that has the component type Type now */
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

    /** Who looks at the world */
    MWorldViews Views;

    /** What is solid in it */
    MWorldSolids Solids;

    /** The change lists, by number */
    TArray<FChangeList> ChangeLists;

    /** The change list that hears of no change while ChangeQuietly runs, or IndexNone */
    int32 QuietList = IndexNone;

    /** By the storage id of a component type: the change lists that watch it */
    TDenseMap<uint32, TArray<int32>> Watchers;

#if ENGINE_BUILD_DEBUG
    /** The thread that made the world, the only one that may change its components */
    uint64 OwnerThread = GetThreadKey();
#endif

    /** The entity with each lasting id, by its number */
    TMap<FEntityId, uint32> EntitiesById;

    /** The children of each parent, by number, in the order they were put under it */
    TEntityMap<TArray<uint32>> ChildrenByParent;

    /** The entities and their components */
    entt::registry Registry;

    /** How many places KeptStorages has, several times the usual number of types */
    static constexpr int32 KeptCount = 256;

    /** By a part of the storage id: where the components of the types in use are, as most code asks for components all the time */
    TStaticArray<FKeptStorage, KeptCount> KeptStorages;

    /** The world's hookups to the registry's signals; after it, so they let go before it ends */
    TArray<entt::scoped_connection> Connections;

    /** The started world subsystems, in run order: by Order, then in the order they were added */
    TArray<FSubsystemEntry> Subsystems;

    /** The world subsystems made since the last start, which join before the next tick group */
    TArray<FSubsystemEntry> NewSubsystems;

    /** Every world subsystem in the order it was initialized, so they deinitialize in reverse */
    TArray<SSubsystem*> InitializeOrder;

    /** The registered subsystems the world makes when a component they are used with is first added */
    TArray<const struct FSubsystemType*> WaitingSubsystems;

    /** Every entity's behaviors in the order added, which is the order they start and run */
    TArray<BBehavior*> Scheduled;

    /** Those of them that do something in a fixed step, and in a frame, for each tick group */
    TStaticArray<TArray<BBehavior*>, 8> Stepped;

    /** True when a behavior may have to start, or to run or stop, before the next step */
    bool bBehaviorsChanged = false;

    /** Behaviors taken off their entities, kept until no step is running */
    TArray<TUniquePtr<BBehavior>> Removed;

    /** The behaviors on entities, by their serial numbers */
    TMap<uint64, BBehavior*> BehaviorsBySerial;

    /** Goes up each time something changes which entities are active */
    uint64 ActivityChanges = 1;

    /** The serial number of the next behavior added */
    uint64 NextBehaviorSerial = 1;

    /** The registered types whose subsystems the world makes, or null */
    const class MComponentRegistry* Types = nullptr;

    /** What the world is for */
    EWorldType WorldType = EWorldType::Game;

    /** The session the world's subsystems initialize with, whose subsystems a game world runs too */
    class MSession* Session = nullptr;

    /** The empty session of a world made without one */
    TUniquePtr<class MSession> EmptySession;

    /** Entities to destroy at the end of the step */
    TArray<FEntity> PendingDestroys;

    /** Where the world's (0, 0, 0) is, in the universe */
    FDoubleVector Origin;

    /** How far this frame's picture is from the step before, 0, to the last step, 1 */
    float DrawnBlend = 1.0f;

    /** How many seconds of frames it ran */
    double Time = 0.0;

    /** True during FixedUpdate and Update, when destruction waits */
    bool bStepping = false;

    /** How many Each loops are running, when destruction also waits */
    int32 IterationDepth = 0;

    /** A number that changes for each transform update, so each transform is computed once */
    uint64 TransformPass = 0;

    /** The change list of the transforms and parents that changed since the last transform update */
    int32 TransformChanges = IndexNone;

    /** How often an entity was made or got another name */
    uint32 NameChanges = 0;

    /** The entities whose world transform moved since the blending last restarted, each once */
    TArray<uint32> MovedHandles;
};

template <typename ComponentType, typename... ArgumentTypes>
ComponentType& FEntity::AddComponent(ArgumentTypes&&... Arguments) const
{
    ENGINE_CHECKF(IsValid(), "FEntity::AddComponent was called on an invalid entity.");
    ENGINE_CHECKF(!HasComponent<ComponentType>(), "The entity {} already has this component.", Handle);
    World->KeepStorage<ComponentType>();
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
ComponentType& FEntity::AddComponent(ComponentType Value) const
{
    ENGINE_CHECKF(IsValid(), "FEntity::AddComponent was called on an invalid entity.");
    ENGINE_CHECKF(!HasComponent<ComponentType>(), "The entity {} already has this component.", Handle);
    World->KeepStorage<ComponentType>();
    return World->Registry.emplace<ComponentType>(MWorld::ToStorage(Handle), MoveTemp(Value));
}

template <typename ComponentType>
const ComponentType& FEntity::GetComponent() const
{
    const ComponentType* const Component = FindComponent<ComponentType>();
    ENGINE_CHECKF(Component != nullptr, "The entity {} has no such component.", Handle);
    return *Component;
}

template <typename ComponentType>
const ComponentType* FEntity::FindComponent() const
{
    return FindUnmarked<ComponentType>();
}

template <typename ComponentType>
ComponentType* FEntity::FindUnmarked() const
{
    // The storage knows a handle of an entity that is gone from the one that took its number
    auto* const Storage = World != nullptr ? World->FindStorage<ComponentType>() : nullptr;
    return Storage != nullptr && Storage->contains(MWorld::ToStorage(Handle)) ? &Storage->get(MWorld::ToStorage(Handle)) : nullptr;
}

template <typename ComponentType>
ComponentType& FEntity::EditComponent() const
{
    ENGINE_CHECKF(HasComponent<ComponentType>(), "The entity {} has no such component to edit.", Handle);
    return World->FindStorage<ComponentType>()->patch(MWorld::ToStorage(Handle));
}

template <typename ComponentType, typename FieldType>
bool FEntity::SetIfChanged(FieldType ComponentType::* Field, const FieldType& Value) const
{
    if (GetComponent<ComponentType>().*Field == Value)
    {
        return false;
    }
    EditComponent<ComponentType>().*Field = Value;
    return true;
}

template <typename ComponentType>
ComponentType* FEntity::FindComponentToEdit() const
{
    return HasComponent<ComponentType>() ? &World->FindStorage<ComponentType>()->patch(MWorld::ToStorage(Handle)) : nullptr;
}

template <typename ComponentType>
ComponentType& FEntity::FindOrAddComponent() const
{
    ENGINE_CHECKF(IsValid(), "FEntity::FindOrAddComponent was called on an invalid entity.");
    if (HasComponent<ComponentType>())
    {
        return World->FindStorage<ComponentType>()->patch(MWorld::ToStorage(Handle));
    }
    World->KeepStorage<ComponentType>();
    return World->Registry.emplace<ComponentType>(MWorld::ToStorage(Handle));
}

template <typename ComponentType>
bool FEntity::HasComponent() const
{
    const auto* const Storage = World != nullptr ? World->FindStorage<ComponentType>() : nullptr;
    return Storage != nullptr && Storage->contains(MWorld::ToStorage(Handle));
}

template <typename ComponentType>
void FEntity::RemoveComponent() const
{
    if (IsValid())
    {
        World->Registry.remove<ComponentType>(MWorld::ToStorage(Handle));
    }
}

template <typename SubsystemType, typename... ArgumentTypes>
SubsystemType& MWorld::AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments)
{
    static_assert(TIsDerivedFrom<SubsystemType, SSubsystem>, "AddSubsystem takes a class that derives from SSubsystem; behaviors go on entities, with FEntity::AddBehavior.");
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
    // A session also holds services that are no subsystems, such as the asset loader; a world has none of its own
    if constexpr (TIsDerivedFrom<SubsystemType, SSubsystem>)
    {
        if (const FSubsystemEntry* const Entry = FindOwnSubsystem(&SubsystemTypeKey<SubsystemType>))
        {
            return static_cast<SubsystemType*>(Entry->Subsystem.Get());
        }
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
        if (SSubsystem* const Subsystem = GetRunning(Running->Subsystems[Index], Group))
        {
            Function(*Subsystem);
        }
    }
    for (int32 Index = 0; Index < Subsystems.Num(); ++Index)
    {
        if (SSubsystem* const Subsystem = GetRunning(Subsystems[Index], Group))
        {
            Function(*Subsystem);
        }
    }
}

template <typename... ComponentTypes, typename FunctionType>
void MWorld::Each(FunctionType&& Function)
{
    ++IterationDepth;
    const auto View = Registry.view<ComponentTypes...>();
    for (const entt::entity Handle : View)
    {
        Function(FEntity(this, ToHandle(Handle)), static_cast<const ComponentTypes&>(View.template get<ComponentTypes>(Handle))...);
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
    const int32 Number = ChangeLists.Num() - 1;
    (Watch<ComponentTypes>(Number), ...);

    // The list starts with what is there now, so its owner needs no first pass of its own
    (AddExisting(Number, entt::type_hash<ComponentTypes>::value()), ...);
    return Number;
}

template <typename BehaviorType, typename... ArgumentTypes>
BehaviorType& FEntity::AddBehavior(ArgumentTypes&&... Arguments) const
{
    static_assert(TIsDerivedFrom<BehaviorType, BBehavior>, "AddBehavior takes a class that derives from BBehavior; managers are subsystems, added with MWorld::AddSubsystem.");
    ENGINE_CHECKF(IsValid(), "FEntity::AddBehavior was called on an invalid entity.");
    TUniquePtr<BehaviorType> Behavior = MakeUnique<BehaviorType>(Forward<ArgumentTypes>(Arguments)...);
    BehaviorType& Result = *Behavior;
    World->AttachBehavior(*this, MoveTemp(Behavior), MWorld::GetSteps<BehaviorType>());
    return Result;
}

template <typename BehaviorType>
BehaviorType* FEntity::FindBehavior() const
{
    const CBehaviorListComponent* const List = FindComponent<CBehaviorListComponent>();
    if (List == nullptr)
    {
        return nullptr;
    }
    for (const TUniquePtr<BBehavior>& Behavior : List->Behaviors)
    {
        if (BehaviorType* const Typed = dynamic_cast<BehaviorType*>(Behavior.Get()))
        {
            return Typed;
        }
    }
    return nullptr;
}

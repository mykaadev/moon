#pragma once

#include "CoreMinimal.h"
#include "World/EntityId.h"

// The entity storage. Its types never appear in a function or member that games use; the
// templates below need it in the header
#include <entt/entity/registry.hpp>

class MWorld;

// When in a step a behaviour runs. The groups run in this order
enum class ETickGroup : uint8
{
    PrePhysics,  // Controls, movement, gameplay rules
    Physics,     // The physics simulation, which moves the bodies and finds their contacts
    PostPhysics, // Work that needs where things ended up, such as collisions and scores
    Late,        // After the world transforms are up to date, such as cameras
};

// A handle to an entity of a world. It stays safe after the entity is destroyed: IsValid
// turns false, and a new entity never answers to an old handle
//
//     FEntity Ship = World.CreateEntity("Ship");
//     Ship.Add<FTransformComponent>();
//     Ship.Get<FTransformComponent>().Local.Location = {0.0f, 100.0f, 0.0f};
class FEntity final
{
public: // Functions
    /** An invalid handle */
    FEntity() = default;

    /** True while the entity exists */
    [[nodiscard]] bool IsValid() const;

    /** Adds a component made from Arguments and returns it. The entity must not have one yet */
    template <typename ComponentType, typename... ArgumentTypes>
    ComponentType& Add(ArgumentTypes&&... Arguments) const;

    /** Adds Value as a component, such as Add<FNameComponent>({.Name = "Rock"}). The entity must not have one yet */
    template <typename ComponentType>
    ComponentType& Add(ComponentType Value) const;

    /** The component of the entity. Checks that it has one */
    template <typename ComponentType>
    [[nodiscard]] ComponentType& Get() const;

    /** The component of the entity, or null when it has none */
    template <typename ComponentType>
    [[nodiscard]] ComponentType* Find() const;

    /** True when the entity has the component */
    template <typename ComponentType>
    [[nodiscard]] bool Has() const;

    /** Removes the component, when the entity has one */
    template <typename ComponentType>
    void Remove() const;

    /** Makes Parent the parent of this entity, keeping its local transform. Returns false, and changes nothing, when that would make a loop. An invalid Parent detaches the entity */
    bool SetParent(FEntity Parent) const;

    /** The parent, or an invalid handle */
    [[nodiscard]] FEntity GetParent() const;

    /** The first child of this entity named Name, in the world's order, or an invalid handle */
    [[nodiscard]] FEntity FindChild(FStringView Name) const;

    /** The name given when the entity was created */
    [[nodiscard]] FStringView GetName() const;

    /** The lasting id of an authored entity, or the empty id */
    [[nodiscard]] FEntityId GetId() const;

    /** Gives the entity a lasting id, as scenes, the editor and undo do; the empty id takes it away */
    void SetId(FEntityId Id) const;

    /** False for an entity that is switched off, or under one that is: it is not drawn, and behaviours that check this leave it alone */
    [[nodiscard]] bool IsActive() const;

    /** The entity's own switch, whatever its parents say */
    [[nodiscard]] bool IsActiveSelf() const;

    /** Switches the entity on or off; an entity is on when made */
    void SetActive(bool bActive) const;

    /** The Outliner folder the entity is in, or empty */
    [[nodiscard]] FStringView GetFolder() const;

    /** Puts the entity in the Outliner folder Folder; empty takes it out of any */
    void SetFolder(FStringView Folder) const;

    /** Destroys the entity and its children at the end of the current step, or at once outside a step */
    void Destroy() const;

    /** The world of the entity, or null for an invalid handle */
    [[nodiscard]] MWorld* GetWorld() const { return World; }

    /** A number for logs, unique among the living entities of the world */
    [[nodiscard]] uint32 GetNumber() const { return Handle; }

    /** Equal when both refer to the same entity of the same world */
    [[nodiscard]] bool operator==(const FEntity& Other) const = default;

private:
    // The world makes handles
    friend class MWorld;

    /** A handle to Handle in InWorld */
    FEntity(MWorld* InWorld, uint32 InHandle)
        : World(InWorld), Handle(InHandle)
    {
    }

    /** The handle as the storage knows it */
    [[nodiscard]] entt::entity GetStorageHandle() const { return static_cast<entt::entity>(Handle); }

private: // Variables
    /** The world, or null */
    MWorld* World = nullptr;

    /** The entity's number and generation, as the storage knows them */
    uint32 Handle = static_cast<uint32>(entt::entity(entt::null));
};

// Gameplay logic. A behaviour runs over the entities that have the components it needs, each
// step of its tick group: moving everything that has a velocity, mining the rock under the
// laser, opening the doors that a player stands near. Components hold the data; behaviours
// change it. A world runs its behaviours in their tick group, in the order they were added
class MBehaviour
{
public: // Functions
    /** Virtual, so the world can destroy any behaviour */
    virtual ~MBehaviour() = default;

    /** Runs once, before the behaviour's first step */
    virtual void OnStart([[maybe_unused]] MWorld& World) {}

    /** Runs once for each fixed step */
    virtual void OnFixedUpdate([[maybe_unused]] MWorld& World, [[maybe_unused]] float FixedDeltaTime) {}

    /** Runs once for each frame, with real time */
    virtual void OnUpdate([[maybe_unused]] MWorld& World, [[maybe_unused]] float DeltaTime) {}
};

// A behaviour that there is one of, which other code finds by its type: a score keeper, a spawn
// director, a save system. A world subsystem lives as long as its world; a session subsystem
// lives across the whole session, through every world the program makes, such as when Play
// stops or another scene opens. Both run each step, as every behaviour does
class MSubsystem : public MBehaviour
{
};

// A behaviour that a world or the session runs, with its tick group
struct FBehaviourEntry final
{
    /** When it runs */
    ETickGroup Group = ETickGroup::PrePhysics;

    /** The behaviour */
    TUniquePtr<MBehaviour> Behaviour;

    /** For a subsystem, a key unique to its type; null for any other behaviour */
    const void* SubsystemType = nullptr;

    /** True once OnStart has run */
    bool bStarted = false;
};

// A key unique to each subsystem type: the address of a constant that each type has its own of
template <typename SubsystemType>
inline constexpr char SubsystemTypeKey = 0;

// The subsystems that live across the whole session. Every world that the application steps
// runs them, in their tick group, before the world's own behaviours; they keep their state when
// a world ends. The application owns the session:
//
//     Application.GetSession().AddSubsystem<MScoreKeeper>(ETickGroup::PostPhysics);
//     MScoreKeeper* Scores = World.GetSubsystem<MScoreKeeper>();
//
// Owner of:   the session subsystems
// Writes:     AddSubsystem
// Reads:      GetSubsystem
// Events:     none
// Uses:       nothing
// Saved:      nothing
class MSession final
{
public: // Functions
    /** Adds the session subsystem SubsystemType to Group, made with Arguments; there is one of each type */
    template <typename SubsystemType, typename... ArgumentTypes>
    SubsystemType& AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments);

    /** The session subsystem of SubsystemType, or null */
    template <typename SubsystemType>
    [[nodiscard]] SubsystemType* GetSubsystem() const;

private:
    // Worlds run the session's subsystems
    friend class MWorld;

private: // Variables
    /** The subsystems, in the order they were added */
    TArray<FBehaviourEntry> Subsystems;
};

// Entities, their components, and the behaviours that run over them. The
// application owns the game's world and steps it; tests make worlds of their own:
//
//     TUniquePtr<MWorld> World = MWorld::Create();
//     World->AddBehaviour<MMovement>(ETickGroup::PrePhysics);
//     FEntity Rock = World->CreateEntity("Rock");
//     Rock.Add<FTransformComponent>();
//     World->FixedUpdate(1.0f / 60.0f);
//
// Owner of:   the entities and their components, the behaviours and world subsystems
// Writes:     CreateEntity, DestroyEntity, AddBehaviour, AddSubsystem, SetSession, the components through FEntity, FixedUpdate, Update
// Reads:      Find, Each, GetEntityCount, GetSubsystem
// Events:     none
// Uses:       Core
// Saved:      nothing yet; worlds are saved in step 3
class MWorld final
{
public: // Functions
    /** An empty world */
    [[nodiscard]] static TUniquePtr<MWorld> Create();

    /** Destroys the world's behaviours and subsystems, then every entity */
    ~MWorld();

    MWorld(const MWorld&) = delete;
    MWorld& operator=(const MWorld&) = delete;

    /** Makes an entity with a name, for people and for Find */
    FEntity CreateEntity(FStringView Name);

    /** Makes an entity again with the number it had (GetNumber), for tools that undo its destruction. Returns an invalid handle when that number, or another entity in its place, is in use */
    FEntity RestoreEntity(uint32 Number, FStringView Name);

    /** The first entity named Name, or an invalid handle */
    [[nodiscard]] FEntity Find(FStringView Name);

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

    /** Adds a behaviour to a tick group, made with Arguments; in a group, behaviours run in the order they were added */
    template <typename BehaviourType, typename... ArgumentTypes>
    BehaviourType& AddBehaviour(ETickGroup Group, ArgumentTypes&&... Arguments);

    /** Adds the world subsystem SubsystemType to Group, made with Arguments; there is one of each type, and it lives as long as the world */
    template <typename SubsystemType, typename... ArgumentTypes>
    SubsystemType& AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments);

    /** The subsystem of SubsystemType: the world's own, or else the session's; null when there is none */
    template <typename SubsystemType>
    [[nodiscard]] SubsystemType* GetSubsystem() const;

    /** The session whose subsystems this world runs too, before its own behaviours; the application sets it */
    void SetSession(MSession* InSession) { Session = InSession; }

    /** Runs Function(FEntity, ComponentTypes&...) for every entity that has all the components. Destroying entities inside is safe: it waits for the end of the step */
    template <typename... ComponentTypes, typename FunctionType>
    void Each(FunctionType&& Function);

    /** The number of living entities */
    [[nodiscard]] int32 GetEntityCount() const;

    /** Computes every world transform now, without blending from the last step: for tools that change a world they do not step, such as an editor */
    void RefreshTransforms();

    /** The type names of Entity's components, such as "FSpriteComponent", sorted, for tools that list them */
    [[nodiscard]] TArray<FString> GetComponentNames(FEntity Entity) const;

    /** Takes one fixed step: new behaviours start, then PrePhysics behaviours, PostPhysics behaviours, world transforms, Late behaviours, then queued destruction. The application calls it; so do tests */
    void FixedUpdate(float FixedDeltaTime);

    /** Takes one frame of real time, in the same order, without moving the previous transforms. The application calls it */
    void Update(float DeltaTime);

private:
    // Handles reach the storage
    friend class FEntity;

    /** Constructor */
    MWorld() = default;

    /** Runs the session's subsystems, then the world's behaviours, of Group: their fixed step when bFixed is true, their frame otherwise */
    void RunBehaviours(ETickGroup Group, bool bFixed, float DeltaTime);

    /** Calls OnStart on the behaviours that have not started yet */
    void StartBehaviours();

    /** Computes the world transform of every entity with a transform */
    void UpdateWorldTransforms();

    /** Destroys the entities queued for destruction */
    void ApplyPendingDestroys();

    /** Destroys Entity and its children now */
    void DestroyNow(FEntity Entity);

private: // Variables
    /** The entities and their components */
    entt::registry Registry;

    /** The behaviours and world subsystems, in the order they were added */
    TArray<FBehaviourEntry> Behaviours;

    /** The session whose subsystems the world runs too, or null */
    MSession* Session = nullptr;

    /** Entities to destroy at the end of the step */
    TArray<FEntity> PendingDestroys;

    /** True during FixedUpdate and Update, when destruction waits */
    bool bStepping = false;

    /** How many Each loops are running, when destruction also waits */
    int32 IterationDepth = 0;

    /** A number that changes for each transform update, so each transform is computed once */
    uint64 TransformPass = 0;
};

template <typename ComponentType, typename... ArgumentTypes>
ComponentType& FEntity::Add(ArgumentTypes&&... Arguments) const
{
    ENGINE_CHECKF(IsValid(), "FEntity::Add was called on an invalid entity.");
    ENGINE_CHECKF(!Has<ComponentType>(), "The entity {} already has this component.", Handle);
    if constexpr (std::is_aggregate_v<ComponentType>)
    {
        return World->Registry.emplace<ComponentType>(GetStorageHandle(), ComponentType{Forward<ArgumentTypes>(Arguments)...});
    }
    else
    {
        return World->Registry.emplace<ComponentType>(GetStorageHandle(), Forward<ArgumentTypes>(Arguments)...);
    }
}

template <typename ComponentType>
ComponentType& FEntity::Add(ComponentType Value) const
{
    ENGINE_CHECKF(IsValid(), "FEntity::Add was called on an invalid entity.");
    ENGINE_CHECKF(!Has<ComponentType>(), "The entity {} already has this component.", Handle);
    return World->Registry.emplace<ComponentType>(GetStorageHandle(), MoveTemp(Value));
}

template <typename ComponentType>
ComponentType& FEntity::Get() const
{
    ComponentType* const Component = Find<ComponentType>();
    ENGINE_CHECKF(Component != nullptr, "The entity {} has no such component.", Handle);
    return *Component;
}

template <typename ComponentType>
ComponentType* FEntity::Find() const
{
    return IsValid() ? World->Registry.try_get<ComponentType>(GetStorageHandle()) : nullptr;
}

template <typename ComponentType>
bool FEntity::Has() const
{
    return IsValid() && World->Registry.all_of<ComponentType>(GetStorageHandle());
}

template <typename ComponentType>
void FEntity::Remove() const
{
    if (IsValid())
    {
        World->Registry.remove<ComponentType>(GetStorageHandle());
    }
}

template <typename BehaviourType, typename... ArgumentTypes>
BehaviourType& MWorld::AddBehaviour(ETickGroup Group, ArgumentTypes&&... Arguments)
{
    TUniquePtr<BehaviourType> Behaviour = MakeUnique<BehaviourType>(Forward<ArgumentTypes>(Arguments)...);
    BehaviourType& Result = *Behaviour;
    Behaviours.Add({.Group = Group, .Behaviour = MoveTemp(Behaviour)});
    return Result;
}

template <typename SubsystemType, typename... ArgumentTypes>
SubsystemType& MWorld::AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments)
{
    static_assert(std::is_base_of_v<MSubsystem, SubsystemType>, "AddSubsystem takes a class that derives from MSubsystem; use AddBehaviour for other behaviours.");
    for (const FBehaviourEntry& Entry : Behaviours)
    {
        ENGINE_CHECKF(Entry.SubsystemType != &SubsystemTypeKey<SubsystemType>, "A world has one subsystem of each type.");
    }
    TUniquePtr<SubsystemType> Subsystem = MakeUnique<SubsystemType>(Forward<ArgumentTypes>(Arguments)...);
    SubsystemType& Result = *Subsystem;
    Behaviours.Add({.Group = Group, .Behaviour = MoveTemp(Subsystem), .SubsystemType = &SubsystemTypeKey<SubsystemType>});
    return Result;
}

template <typename SubsystemType>
SubsystemType* MWorld::GetSubsystem() const
{
    for (const FBehaviourEntry& Entry : Behaviours)
    {
        if (Entry.SubsystemType == &SubsystemTypeKey<SubsystemType>)
        {
            return static_cast<SubsystemType*>(Entry.Behaviour.Get());
        }
    }
    return Session != nullptr ? Session->GetSubsystem<SubsystemType>() : nullptr;
}

template <typename SubsystemType, typename... ArgumentTypes>
SubsystemType& MSession::AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments)
{
    static_assert(std::is_base_of_v<MSubsystem, SubsystemType>, "AddSubsystem takes a class that derives from MSubsystem.");
    ENGINE_CHECKF(GetSubsystem<SubsystemType>() == nullptr, "The session has one subsystem of each type.");
    TUniquePtr<SubsystemType> Subsystem = MakeUnique<SubsystemType>(Forward<ArgumentTypes>(Arguments)...);
    SubsystemType& Result = *Subsystem;
    Subsystems.Add({.Group = Group, .Behaviour = MoveTemp(Subsystem), .SubsystemType = &SubsystemTypeKey<SubsystemType>});
    return Result;
}

template <typename SubsystemType>
SubsystemType* MSession::GetSubsystem() const
{
    for (const FBehaviourEntry& Entry : Subsystems)
    {
        if (Entry.SubsystemType == &SubsystemTypeKey<SubsystemType>)
        {
            return static_cast<SubsystemType*>(Entry.Behaviour.Get());
        }
    }
    return nullptr;
}

template <typename... ComponentTypes, typename FunctionType>
void MWorld::Each(FunctionType&& Function)
{
    ++IterationDepth;
    for (const entt::entity Handle : Registry.view<ComponentTypes...>())
    {
        Function(FEntity(this, static_cast<uint32>(Handle)), Registry.get<ComponentTypes>(Handle)...);
    }
    --IterationDepth;

    // Outside a step, what the loop destroyed goes when the outermost loop ends
    if (IterationDepth == 0 && !bStepping)
    {
        ApplyPendingDestroys();
    }
}

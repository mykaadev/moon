#pragma once

#include "CoreMinimal.h"
#include "World/EntityId.h"

// The entity storage. Its types never appear in a function or member that games use; the
// templates below need it in the header
#include <entt/entity/registry.hpp>

class MWorld;

// When in a step a system runs. Physics will run between PrePhysics and PostPhysics
enum class ETickGroup : uint8
{
    PrePhysics,  // Controls, movement, gameplay rules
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

    /** Adds a behavior made from Arguments. It starts before the next step */
    template <typename BehaviorType, typename... ArgumentTypes>
    BehaviorType& AddBehavior(ArgumentTypes&&... Arguments) const;

    /** Makes Parent the parent of this entity, keeping its local transform. Returns false, and changes nothing, when that would make a loop. An invalid Parent detaches the entity */
    bool SetParent(FEntity Parent) const;

    /** The parent, or an invalid handle */
    [[nodiscard]] FEntity GetParent() const;

    /** The name given when the entity was created */
    [[nodiscard]] FStringView GetName() const;

    /** The lasting id of an authored entity, or the empty id */
    [[nodiscard]] FEntityId GetId() const;

    /** Gives the entity a lasting id, as levels, the editor and undo do; the empty id takes it away */
    void SetId(FEntityId Id) const;

    /** False for an entity that is switched off, or under one that is: it is not drawn, and its behaviors do not run */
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
        : World(InWorld)
        , Handle(InHandle)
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

// Logic over many entities with the same components, such as moving everything that has a
// velocity. One instance for each world; the world calls it in its tick group, in the order
// systems were added
class MSystem
{
public: // Functions
    /** Virtual, so the world can destroy any system */
    virtual ~MSystem() = default;

    /** Runs once for each fixed step */
    virtual void OnFixedUpdate([[maybe_unused]] MWorld& World, [[maybe_unused]] float FixedDeltaTime) {}

    /** Runs once for each frame, with real time */
    virtual void OnUpdate([[maybe_unused]] MWorld& World, [[maybe_unused]] float DeltaTime) {}
};

// Gameplay for one entity, such as a door that opens. The world owns it, starts it before
// the step after it was added, and ends it when its entity is destroyed
class MBehavior
{
public: // Functions
    /** Virtual, so the world can destroy any behavior */
    virtual ~MBehavior() = default;

    /** Runs once, at the start of the first fixed step or frame update after the behavior was added, whichever comes first */
    virtual void OnStart() {}

    /** Runs once for each fixed step, after the PrePhysics systems */
    virtual void OnFixedUpdate([[maybe_unused]] float FixedDeltaTime) {}

    /** Runs once for each frame, with real time */
    virtual void OnUpdate([[maybe_unused]] float DeltaTime) {}

    /** Runs when the entity is destroyed, or the world ends */
    virtual void OnDestroy() {}

    /** The entity the behavior belongs to */
    [[nodiscard]] FEntity GetEntity() const { return Entity; }

    /** The world of the entity */
    [[nodiscard]] MWorld& GetWorld() const { return *Entity.GetWorld(); }

private:
    // The world attaches, starts and ends behaviors
    friend class MWorld;

private: // Variables
    /** The entity */
    FEntity Entity;

    /** True once OnStart has run */
    bool bStarted = false;
};

// Entities, their components, the systems that run over them and the behaviors on them. The
// application owns the game's world and steps it; tests make worlds of their own:
//
//     TUniquePtr<MWorld> World = MWorld::Create();
//     World->AddSystem<MMovementSystem>(ETickGroup::PrePhysics);
//     FEntity Rock = World->CreateEntity("Rock");
//     Rock.Add<FTransformComponent>();
//     World->FixedUpdate(1.0f / 60.0f);
//
// Owner of:   the entities and their components, the systems, the behaviors
// Writes:     CreateEntity, DestroyEntity, AddSystem, the components through FEntity, FixedUpdate, Update
// Reads:      Find, Each, GetEntityCount
// Events:     MBehavior::OnStart and OnDestroy
// Uses:       Core
// Saved:      nothing yet; worlds are saved in step 3
class MWorld final
{
public: // Functions
    /** An empty world */
    [[nodiscard]] static TUniquePtr<MWorld> Create();

    /** Ends every behavior, then destroys every entity */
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

    /** Destroys every entity now, ending their behaviors, as a tool does before it opens another level. Not during a step */
    void Clear();

    /** Adds a system to a tick group; in a group, systems run in the order they were added */
    template <typename SystemType, typename... ArgumentTypes>
    SystemType& AddSystem(ETickGroup Group, ArgumentTypes&&... Arguments);

    /** Runs Function(FEntity, ComponentTypes&...) for every entity that has all the components. Destroying entities inside is safe: it waits for the end of the step */
    template <typename... ComponentTypes, typename FunctionType>
    void Each(FunctionType&& Function);

    /** The number of living entities */
    [[nodiscard]] int32 GetEntityCount() const;

    /** Computes every world transform now, without blending from the last step: for tools that change a world they do not step, such as an editor */
    void RefreshTransforms();

    /** The type names of Entity's components, such as "FSpriteComponent", sorted, for tools that list them */
    [[nodiscard]] TArray<FString> GetComponentNames(FEntity Entity) const;

    /** Takes one fixed step: PrePhysics systems, behaviors, PostPhysics systems, world transforms, Late systems, then queued destruction. The application calls it; so do tests */
    void FixedUpdate(float FixedDeltaTime);

    /** Takes one frame of real time, in the same order, without moving the previous transforms. The application calls it */
    void Update(float DeltaTime);

private:
    // Handles reach the storage
    friend class FEntity;

    /** A system and its tick group */
    struct FSystemEntry final
    {
        /** When it runs */
        ETickGroup Group = ETickGroup::PrePhysics;

        /** The system */
        TUniquePtr<MSystem> System;
    };

    /** Constructor */
    MWorld() = default;

    /** Runs the systems of Group: their fixed step when bFixed is true, their frame otherwise */
    void RunSystems(ETickGroup Group, bool bFixed, float DeltaTime);

    /** Starts the behaviors that have not started yet */
    void StartBehaviors();

    /** Computes the world transform of every entity with a transform */
    void UpdateWorldTransforms();

    /** Destroys the entities queued for destruction */
    void ApplyPendingDestroys();

    /** Destroys Entity, its children and its behaviors now */
    void DestroyNow(FEntity Entity);

    /** Takes ownership of a new behavior for Entity */
    void AttachBehavior(FEntity Entity, TUniquePtr<MBehavior> Behavior);

private: // Variables
    /** The entities and their components */
    entt::registry Registry;

    /** The systems, in the order they were added */
    TArray<FSystemEntry> Systems;

    /** The behaviors, in the order they were added */
    TArray<TUniquePtr<MBehavior>> Behaviors;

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

template <typename BehaviorType, typename... ArgumentTypes>
BehaviorType& FEntity::AddBehavior(ArgumentTypes&&... Arguments) const
{
    ENGINE_CHECKF(IsValid(), "FEntity::AddBehavior was called on an invalid entity.");
    TUniquePtr<BehaviorType> Behavior = MakeUnique<BehaviorType>(Forward<ArgumentTypes>(Arguments)...);
    BehaviorType& Result = *Behavior;
    World->AttachBehavior(*this, MoveTemp(Behavior));
    return Result;
}

template <typename SystemType, typename... ArgumentTypes>
SystemType& MWorld::AddSystem(ETickGroup Group, ArgumentTypes&&... Arguments)
{
    TUniquePtr<SystemType> System = MakeUnique<SystemType>(Forward<ArgumentTypes>(Arguments)...);
    SystemType& Result = *System;
    Systems.Add({Group, MoveTemp(System)});
    return Result;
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

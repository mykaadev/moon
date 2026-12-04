#pragma once

#include "CoreMinimal.h"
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
//     Rock.Add<FTransformComponent>();
//     Rock.AddBehavior<MSpinner>();
//     World->FixedUpdate(1.0f / 60.0f);
class MWorld final
{
public: // Functions
    /** An empty world */
    [[nodiscard]] static TUniquePtr<MWorld> Create();

    /** Destroys the world's behaviors and subsystems, then every entity */
    ~MWorld();

    MWorld(const MWorld&) = delete;
    MWorld& operator=(const MWorld&) = delete;

    /** Makes an entity with a name, for people and for Find */
    MEntity CreateEntity(FStringView Name);


    /** The first entity named Name, or an invalid handle */
    [[nodiscard]] MEntity Find(FStringView Name);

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

    /** Adds the scene subsystem SubsystemType to Group, made with Arguments; there is one of each type, and it lives as long as the world */
    template <typename SubsystemType, typename... ArgumentTypes>
    SubsystemType& AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments);

    /** The subsystem of SubsystemType: the world's own, or else the session's; null when there is none */
    template <typename SubsystemType>
    [[nodiscard]] SubsystemType* GetSubsystem() const;

    /** The session whose subsystems this world runs too, before its own; the application sets it */
    void SetSession(class MSession* InSession) { Session = InSession; }

    /** Runs Function(MEntity, ComponentTypes&...) for every entity that has all the components. Destroying entities inside is safe: it waits for the end of the step */
    template <typename... ComponentTypes, typename FunctionType>
    void Each(FunctionType&& Function);

    /** The number of living entities */
    [[nodiscard]] int32 GetEntityCount() const;

    /** Computes every world transform now, without blending from the last step: for tools that change a world they do not step, such as an editor */
    void RefreshTransforms();

    /** The type names of Entity's components, such as "FSpriteComponent", sorted, for tools that list them */
    [[nodiscard]] TArray<FString> GetComponentNames(MEntity Entity) const;

    /** Takes one fixed step: new subsystems and behaviors start, then each tick group runs (PrePhysics, Physics, PostPhysics, the world transforms, Late), its subsystems before its behaviors, then queued destruction. The application calls it; so do tests */
    void FixedUpdate(float FixedDeltaTime);

    /** Takes one frame of real time, in the same order, without moving the previous transforms. The application calls it */
    void Update(float DeltaTime);

    /** The active camera with the highest priority, or an invalid handle */
    [[nodiscard]] MEntity FindViewCamera();

    /** Where the world's (0, 0, 0) is, in the universe. Locations stay small, and precise, near the origin */
    [[nodiscard]] const FDoubleVector& GetOrigin() const { return Origin; }

    /** Location, in the world, as a location in the universe */
    [[nodiscard]] FDoubleVector ToUniverse(const FVector& Location) const { return Origin + FDoubleVector::From(Location); }

    /** Location, in the universe, as a location in the world */
    [[nodiscard]] FVector FromUniverse(const FDoubleVector& Location) const { return (Location - Origin).ToVector(); }

    /** Moves the world's origin by Offset: every entity without a parent moves by -Offset, so nothing moves in the universe; subsystems and behaviors hear of it. Not inside Each */
    void ShiftOrigin(const FVector& Offset);

private:
    // Handles reach the storage
    friend class MEntity;

    /** Constructor */
    MWorld();

    /** Runs the session's subsystems, the world's, then the entities' behaviors, of Group: their fixed step when bFixed is true, their frame otherwise */
    void RunGroup(ETickGroup Group, bool bFixed, float DeltaTime);

    /** Starts the subsystems that have not started; then sets up the new behaviors, runs OnEnable and OnDisable for those whose switch changed, and starts the new ones */
    void StartNew();

    /** Runs OnEnable or OnDisable on Behavior when whether it should run changed: it is set up, on, and its entity is active */
    static void UpdateRunning(MBehavior& Behavior);

    /** Gives Entity the behavior Behavior, after its others, and schedules it */
    void AttachBehavior(MEntity Entity, TUniquePtr<MBehavior> Behavior);

    /** Takes Behavior off its entity, then runs its OnDisable and OnDestroy; the world keeps it until no step is running */
    void DetachBehavior(MBehavior& Behavior);

    /** Lets go of the behaviors that were taken off their entities */
    void ReleaseRemovedBehaviors();

    /** Computes the world transform of every entity with a transform */
    void UpdateWorldTransforms();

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

private: // Variables
    /** The entity with each lasting id, by its number */
    TMap<FEntityId, uint32> EntitiesById;

    /** The children of each parent, by number, in the order they were put under it */
    TMap<uint32, TArray<uint32>> ChildrenByParent;

    /** The entities and their components */
    entt::registry Registry;

    /** The scene subsystems, in the order they were added */
    TArray<FSubsystemEntry> Subsystems;

    /** Every entity's behaviors, in the order they were added: the order they start and run in. The entities own them */
    TArray<MBehavior*> Scheduled;

    /** Behaviors taken off their entities, kept until no step is running, so a step never sees one vanish */
    TArray<TUniquePtr<MBehavior>> Removed;

    /** The behaviors on entities, by their serial numbers */
    TMap<uint64, MBehavior*> BehaviorsBySerial;

    /** The serial number of the next behavior added */
    uint64 NextBehaviorSerial = 1;

    /** The session whose subsystems the world runs too, or null */
    class MSession* Session = nullptr;

    /** Entities to destroy at the end of the step */
    TArray<MEntity> PendingDestroys;

    /** Where the world's (0, 0, 0) is, in the universe */
    FDoubleVector Origin;

    /** True during FixedUpdate and Update, when destruction waits */
    bool bStepping = false;

    /** How many Each loops are running, when destruction also waits */
    int32 IterationDepth = 0;

    /** A number that changes for each transform update, so each transform is computed once */
    uint64 TransformPass = 0;
};

template <typename ComponentType, typename... ArgumentTypes>
ComponentType& MEntity::Add(ArgumentTypes&&... Arguments) const
{
    ENGINE_CHECKF(IsValid(), "MEntity::Add was called on an invalid entity.");
    ENGINE_CHECKF(!Has<ComponentType>(), "The entity {} already has this component.", Handle);
    if constexpr (std::is_aggregate_v<ComponentType>)
    {
        return World->Registry.emplace<ComponentType>(static_cast<entt::entity>(Handle), ComponentType{Forward<ArgumentTypes>(Arguments)...});
    }
    else
    {
        return World->Registry.emplace<ComponentType>(static_cast<entt::entity>(Handle), Forward<ArgumentTypes>(Arguments)...);
    }
}

template <typename ComponentType>
ComponentType& MEntity::Add(ComponentType Value) const
{
    ENGINE_CHECKF(IsValid(), "MEntity::Add was called on an invalid entity.");
    ENGINE_CHECKF(!Has<ComponentType>(), "The entity {} already has this component.", Handle);
    return World->Registry.emplace<ComponentType>(static_cast<entt::entity>(Handle), MoveTemp(Value));
}

template <typename ComponentType>
ComponentType& MEntity::Get() const
{
    ComponentType* const Component = Find<ComponentType>();
    ENGINE_CHECKF(Component != nullptr, "The entity {} has no such component.", Handle);
    return *Component;
}

template <typename ComponentType>
ComponentType* MEntity::Find() const
{
    return IsValid() ? World->Registry.try_get<ComponentType>(static_cast<entt::entity>(Handle)) : nullptr;
}

template <typename ComponentType>
ComponentType& MEntity::FindOrAdd() const
{
    ENGINE_CHECKF(IsValid(), "MEntity::FindOrAdd was called on an invalid entity.");
    return World->Registry.get_or_emplace<ComponentType>(static_cast<entt::entity>(Handle));
}

template <typename ComponentType>
bool MEntity::Has() const
{
    return IsValid() && World->Registry.all_of<ComponentType>(static_cast<entt::entity>(Handle));
}

template <typename ComponentType>
void MEntity::Remove() const
{
    if (IsValid())
    {
        World->Registry.remove<ComponentType>(static_cast<entt::entity>(Handle));
    }
}

template <typename SubsystemType, typename... ArgumentTypes>
SubsystemType& MWorld::AddSubsystem(ETickGroup Group, ArgumentTypes&&... Arguments)
{
    static_assert(std::is_base_of_v<MSubsystem, SubsystemType>, "AddSubsystem takes a class that derives from MSubsystem; behaviors go on entities, with MEntity::AddBehavior.");
    for (const FSubsystemEntry& Entry : Subsystems)
    {
        ENGINE_CHECKF(Entry.Type != &SubsystemTypeKey<SubsystemType>, "A world has one subsystem of each type.");
    }
    TUniquePtr<SubsystemType> Subsystem = MakeUnique<SubsystemType>(Forward<ArgumentTypes>(Arguments)...);
    SubsystemType& Result = *Subsystem;
    Subsystems.Add({.Group = Group, .Subsystem = MoveTemp(Subsystem), .Type = &SubsystemTypeKey<SubsystemType>});
    return Result;
}

template <typename SubsystemType>
SubsystemType* MWorld::GetSubsystem() const
{
    for (const FSubsystemEntry& Entry : Subsystems)
    {
        if (Entry.Type == &SubsystemTypeKey<SubsystemType>)
        {
            return static_cast<SubsystemType*>(Entry.Subsystem.Get());
        }
    }
    return Session != nullptr ? Session->GetSubsystem<SubsystemType>() : nullptr;
}

template <typename... ComponentTypes, typename FunctionType>
void MWorld::Each(FunctionType&& Function)
{
    ++IterationDepth;
    for (const entt::entity Handle : Registry.view<ComponentTypes...>())
    {
        Function(MEntity(this, static_cast<uint32>(Handle)), Registry.get<ComponentTypes>(Handle)...);
    }
    --IterationDepth;

    // Outside a step, what the loop destroyed goes when the outermost loop ends
    if (IterationDepth == 0 && !bStepping)
    {
        ApplyPendingDestroys();
    }
}

template <typename BehaviorType, typename... ArgumentTypes>
BehaviorType& MEntity::AddBehavior(ArgumentTypes&&... Arguments) const
{
    static_assert(std::is_base_of_v<MBehavior, BehaviorType>, "AddBehavior takes a class that derives from MBehavior; managers are subsystems, added with MWorld::AddSubsystem.");
    ENGINE_CHECKF(IsValid(), "MEntity::AddBehavior was called on an invalid entity.");
    TUniquePtr<BehaviorType> Behavior = MakeUnique<BehaviorType>(Forward<ArgumentTypes>(Arguments)...);
    BehaviorType& Result = *Behavior;
    World->AttachBehavior(*this, MoveTemp(Behavior));
    return Result;
}

template <typename BehaviorType>
BehaviorType* MEntity::FindBehavior() const
{
    const FBehaviorListComponent* const List = IsValid() ? Find<FBehaviorListComponent>() : nullptr;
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

#pragma once

#include "CoreMinimal.h"
#include "World/FEntityId.h"
#include "World/WorldTypes.h"

// A handle to an entity of a world. It stays safe after the entity is destroyed: IsValid
// turns false, and a new entity never answers to an old handle
//
//     MEntity Ship = World.CreateEntity("Ship");
//     Ship.AddComponent<FTransformComponent>();
//     Ship.EditComponent<FTransformComponent>().Local.Location = FVector(0.0f, 100.0f, 0.0f);
//
// The templates are in World/MWorld.h. They are inline, so the compiler says "used but never defined" at
// the line that uses one without that header; else only the linker would say so, and only in some builds
class MEntity final
{
public: // Functions
    /** An invalid handle */
    MEntity() = default;

    /** True while the entity exists */
    [[nodiscard]] bool IsValid() const;

    /** Adds a component made from Arguments and returns it, such as AddComponent<FNameComponent>().Name = "Rock". The entity must not have one yet */
    template <typename ComponentType, typename... ArgumentTypes>
    inline ComponentType& AddComponent(ArgumentTypes&&... Arguments) const;

    /** Adds Value, a component filled before, such as AddComponent(Light). The entity must not have one yet */
    template <typename ComponentType>
    inline ComponentType& AddComponent(ComponentType Value) const;

    /** The component of the entity, to read. Checks that it has one */
    template <typename ComponentType>
    [[nodiscard]] inline const ComponentType& GetComponent() const;

    /** The component of the entity, to read, or null when it has none */
    template <typename ComponentType>
    [[nodiscard]] inline const ComponentType* FindComponent() const;

    /** The component of the entity, to change: the world's change lists hear that it changed. Checks that it has one */
    template <typename ComponentType>
    [[nodiscard]] inline ComponentType& EditComponent() const;

    /** The component of the entity, to change, or null when it has none: the world's change lists hear that it changed */
    template <typename ComponentType>
    [[nodiscard]] inline ComponentType* FindComponentToEdit() const;

    /**
     * Sets the field Field of the entity's component to Value when it differs, so the world's
     * change lists hear only of real changes; true when it changed. Checks that it has one
     *
     *     bChanged |= Rock.SetIfChanged(&FStaticMeshComponent::Mesh, Type.Mesh);
     */
    template <typename ComponentType, typename FieldType>
    inline bool SetIfChanged(FieldType ComponentType::* Field, const FieldType& Value) const;

    /** Tells the world's change lists that every component of the entity changed, as a tool does after it wrote them as text */
    void MarkChanged() const;

    /** The component of the entity, to change, added with its defaults when it has none; the world's change lists hear that it changed */
    template <typename ComponentType>
    inline ComponentType& FindOrAddComponent() const;

    /** True when the entity has the component */
    template <typename ComponentType>
    [[nodiscard]] inline bool HasComponent() const;

    /** Removes the component, when the entity has one */
    template <typename ComponentType>
    inline void RemoveComponent() const;

    /** Makes Parent the parent of this entity, keeping its local transform. Returns false, and changes nothing, when that would make a loop. An invalid Parent detaches the entity */
    bool SetParent(MEntity Parent) const;

    /** The parent, or an invalid handle */
    [[nodiscard]] MEntity GetParent() const;

    /** The first child of this entity named Name, in the world's order, or an invalid handle */
    [[nodiscard]] MEntity FindChild(FStringView Name) const;

    /** The first child of this entity whose mesh draws the part Part, such as PART_Dish, matched without regard to case, or an invalid handle */
    [[nodiscard]] MEntity FindPartChild(FStringView Part) const;

    /** Its world transform now, from its own and its parents' local transforms, without waiting for the world's update; identity without a transform */
    [[nodiscard]] FTransform ComputeWorldTransform() const;

    /** Its world transform as this frame's picture shows it, between the last two steps, for what follows it in OnUpdate, such as a camera; identity without a transform */
    [[nodiscard]] FTransform ComputeDrawnTransform() const;

    /** Puts an entity that has a transform at Location, in centimeters, with Rotation, both in the world, whatever its parents are; its scale stays as it is */
    void SetWorldPlace(const FVector& Location, const FQuat& Rotation) const;

    /** The entities directly under this one, in the order they were put there */
    [[nodiscard]] TArray<MEntity> GetChildren() const;

    /** The entity's name, for people and for Find */
    [[nodiscard]] FStringView GetName() const;

    /** Renames the entity */
    void SetName(FStringView Name) const;

    /** The lasting id of an authored entity, or the empty id */
    [[nodiscard]] FEntityId GetId() const;

    /** Gives the entity a lasting id, as scenes, the editor and undo do; the empty id takes it away */
    void SetId(FEntityId Id) const;

    /** False for an entity that is switched off, or under one that is: it is not drawn, and behaviors that check this leave it alone */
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

    /** Adds a behavior of BehaviorType, made with Arguments, after the entity's others; it starts before the next step */
    template <typename BehaviorType, typename... ArgumentTypes>
    inline BehaviorType& AddBehavior(ArgumentTypes&&... Arguments) const;

    /** The first behavior of BehaviorType, or of a type derived from it; null when there is none */
    template <typename BehaviorType>
    [[nodiscard]] inline BehaviorType* FindBehavior() const;

    /** Every behavior on the entity, in the order they were added */
    [[nodiscard]] TArray<class MBehavior*> GetBehaviors() const;

    /** Removes Behavior from the entity: its OnDestroy runs now, and it goes at the end of the step, or at once outside a step */
    void RemoveBehavior(class MBehavior& Behavior) const;

    /** The world of the entity, or null for an invalid handle */
    [[nodiscard]] class MWorld* GetWorld() const { return World; }

    /** A number for logs, unique among the living entities of the world */
    [[nodiscard]] uint32 GetNumber() const { return Handle; }

    /** Equal when both refer to the same entity of the same world */
    [[nodiscard]] bool operator==(const MEntity& Other) const = default;

private:
    // The world makes handles
    friend class MWorld;

    // The registry reaches components by type for tools, which tell the change lists themselves
    friend class MComponentRegistry;

    /** The component of the entity, to change without telling the change lists, or null when it has none */
    template <typename ComponentType>
    [[nodiscard]] inline ComponentType* FindUnmarked() const;

    /** The first entity directly under this one for which Predicate(MEntity) is true, or an invalid handle */
    template <typename PredicateType>
    [[nodiscard]] inline MEntity FindChildBy(const PredicateType& Predicate) const;

    /** A handle to Handle in InWorld */
    MEntity(class MWorld* InWorld, uint32 InHandle)
        : World(InWorld), Handle(InHandle)
    {
    }

private: // Variables
    /** The handle of no entity, as the storage knows it */
    static constexpr uint32 NullHandle = 0xFFFFFFFFu;

    /** The world, or null */
    class MWorld* World = nullptr;

    /** The entity's number and generation, as the storage knows them */
    uint32 Handle = NullHandle;
};

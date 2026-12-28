#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntityId.h"
#include "World/Types/WorldTypes.h"

// A handle to an entity of a world; it stays safe after destruction and IsValid turns false
class FEntity final
{
public: // Functions
    /** An invalid handle */
    FEntity() = default;

    /** True while the entity exists */
    [[nodiscard]] bool IsValid() const;

    /** Adds a component made from Arguments and returns it; the entity must not have one yet */
    template <typename ComponentType, typename... ArgumentTypes>
    inline ComponentType& AddComponent(ArgumentTypes&&... Arguments) const;

    /** Adds Value, a component filled before; the entity must not have one yet */
    template <typename ComponentType>
    inline ComponentType& AddComponent(ComponentType Value) const;

    /** The component of the entity, to read. Checks that it has one */
    template <typename ComponentType>
    [[nodiscard]] inline const ComponentType& GetComponent() const;

    /** The component of the entity, to read, or null when it has none */
    template <typename ComponentType>
    [[nodiscard]] inline const ComponentType* FindComponent() const;

    /** The component of the entity, to change; the world's change lists hear of it */
    template <typename ComponentType>
    [[nodiscard]] inline ComponentType& EditComponent() const;

    /** The component to change, or null when missing; the world's change lists hear of it */
    template <typename ComponentType>
    [[nodiscard]] inline ComponentType* FindComponentToEdit() const;

    /** Sets Field of the entity's component to Value only when it differs; true when it changed */
    template <typename ComponentType, typename FieldType>
    inline bool SetIfChanged(FieldType ComponentType::* Field, const FieldType& Value) const;

    /** Tells the world's change lists that every component of the entity changed */
    void MarkChanged() const;

    /** The component to change, added with defaults when missing */
    template <typename ComponentType>
    inline ComponentType& FindOrAddComponent() const;

    /** True when the entity has the component */
    template <typename ComponentType>
    [[nodiscard]] inline bool HasComponent() const;

    /** Removes the component, when the entity has one */
    template <typename ComponentType>
    inline void RemoveComponent() const;

    /** Makes Parent the parent keeping the local transform; false when it would loop */
    bool SetParent(FEntity Parent) const;

    /** The parent, or an invalid handle */
    [[nodiscard]] FEntity GetParent() const;

    /** The first child of this entity named Name, in the world's order, or an invalid handle */
    [[nodiscard]] FEntity FindChild(FStringView Name) const;

    /** The first child whose mesh draws the part Part, matched without case, or an invalid handle */
    [[nodiscard]] FEntity FindPartChild(FStringView Part) const;

    /** Its world transform now, from local transforms; identity without a transform */
    [[nodiscard]] FTransform ComputeWorldTransform() const;

    /** True when its transform is relative to its parent rather than to the world */
    [[nodiscard]] bool HasSpace() const;

    /** What its transform is relative to: its parent, or the bone of its parent that it is attached to. Identity without a parent */
    [[nodiscard]] FTransform ComputeSpace() const;

    /** Its world transform as this frame's picture shows it; identity without one */
    [[nodiscard]] FTransform ComputeDrawnTransform() const;

    /** Puts an entity with a transform at Location with Rotation, both in world space */
    void SetWorldPlace(const FVector& Location, const FQuat& Rotation) const;

    /** The entities directly under this one, in the order they were put there */
    [[nodiscard]] TArray<FEntity> GetChildren() const;

    /** The entity's name, for people and for Find */
    [[nodiscard]] FStringView GetName() const;

    /** Renames the entity */
    void SetName(FStringView Name) const;

    /** The lasting id of an authored entity, or the empty id */
    [[nodiscard]] FEntityId GetId() const;

    /** Gives the entity a lasting id, as scenes, the editor and undo do; the empty id takes it away */
    void SetId(FEntityId Id) const;

    /** False for an entity switched off or under one that is; it is not drawn */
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

    /** Adds a behavior of BehaviorType made with Arguments after the others */
    template <typename BehaviorType, typename... ArgumentTypes>
    inline BehaviorType& AddBehavior(ArgumentTypes&&... Arguments) const;

    /** The first behavior of BehaviorType, or of a type derived from it; null when there is none */
    template <typename BehaviorType>
    [[nodiscard]] inline BehaviorType* FindBehavior() const;

    /** Every behavior on the entity, in the order they were added */
    [[nodiscard]] TArray<class BBehavior*> GetBehaviors() const;

    /** Removes Behavior: OnDestroy runs now and it goes at the end of the step */
    void RemoveBehavior(class BBehavior& Behavior) const;

    /** The world of the entity, or null for an invalid handle */
    [[nodiscard]] class MWorld* GetWorld() const { return World; }

    /** A number for logs, unique among the living entities of the world */
    [[nodiscard]] uint32 GetNumber() const { return Handle; }

    /** Its hash for sets and maps */
    [[nodiscard]] uint64 GetTypeHash() const { return HashCombine(reinterpret_cast<uint64>(World), Handle); }

    /** Equal when both refer to the same entity of the same world */
    [[nodiscard]] bool operator==(const FEntity& Other) const = default;

private:
    // The world makes handles
    friend class MWorld;

    // The registry reaches components by type for tools, which tell the change lists themselves
    friend class MComponentRegistry;

    /** The component of the entity, to change without telling the change lists; null if none */
    template <typename ComponentType>
    [[nodiscard]] inline ComponentType* FindUnmarked() const;

    /** The first entity directly under this one for which Predicate is true, or invalid */
    template <typename PredicateType>
    [[nodiscard]] inline FEntity FindChildBy(const PredicateType& Predicate) const;

    /** A handle to Handle in InWorld */
    FEntity(class MWorld* InWorld, uint32 InHandle)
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

#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"
#include "World/WorldTypes.h"

// A script on one entity: the ship's controls, a rock's spin, a door that opens when the player
// is near. An entity holds as many behaviors as it needs, and they work together: each finds
// the others on its entity, and reaches other entities through references. Components hold the
// data the engine reads, such as a sprite or a body; behaviors hold their own variables and
// change the entity. The world runs behaviors of entities that are active, each step of their
// tick group, after the subsystems, in the order they were added. A behavior's MPROPERTY variables
// show in Details and are saved in scenes and prefabs, once its type is registered with the
// application's component types:
//
//     class MSpinner final : public MBehavior
//     {
//     public:
//         void OnUpdate(float DeltaTime) override { GetEntity().Edit<FTransformComponent>().Local.Rotation.Yaw += Speed * DeltaTime; }
//         MPROPERTY(EditAnywhere)
//         float Speed = 90.0f;
//     };
//
//     Rock.AddBehavior<MSpinner>().Speed = 45.0f;
class MBehavior
{
public: // Functions
    /** Virtual, so the world can destroy any behavior */
    virtual ~MBehavior() = default;

    /** Runs once, when the behavior's entity is first active, before any behavior added with it starts; even while the behavior is switched off. Its saved values are already read: find other behaviors and entities, and bind to events here */
    virtual void OnSetup() {}

    /** Runs each time the behavior begins to run: after OnSetup when it is on, and whenever it, or its entity, is switched back on */
    virtual void OnEnable() {}

    /** Runs once, before the behavior's first step, after its first OnEnable */
    virtual void OnStart() {}

    /** Runs once for each fixed step */
    virtual void OnFixedUpdate([[maybe_unused]] float FixedDeltaTime) {}

    /** Runs once for each frame, with real time */
    virtual void OnUpdate([[maybe_unused]] float DeltaTime) {}

    /** Runs each time the behavior stops running: it or its entity is switched off, or it goes while running */
    virtual void OnDisable() {}

    /** Runs once when a behavior that was set up goes: removed, its entity destroyed, or its world ended. One that never got OnSetup, as in a world that is edited and not played, never gets it */
    virtual void OnDestroy() {}

    /** Runs after its values are set from outside its code, also while it is only edited: keep them in range and work out what follows from them */
    virtual void OnValidate() {}

    /** Runs when the world's origin moved by Offset: every location in it is now Offset less, so a location the behavior keeps moves too */
    virtual void OnOriginShifted([[maybe_unused]] const FVector& Offset) {}

    /** The entity it is on */
    [[nodiscard]] MEntity GetEntity() const { return Entity; }

    /** The world of its entity */
    [[nodiscard]] class MWorld& GetWorld() const { return *Entity.GetWorld(); }

    /** The first behavior of BehaviorType, or of a type derived from it, on the same entity; null when there is none */
    template <typename BehaviorType>
    [[nodiscard]] BehaviorType* FindBehavior() const
    {
        return Entity.FindBehavior<BehaviorType>();
    }

    /** False while it is turned off: it does not start or run, but stays on its entity */
    [[nodiscard]] bool IsEnabled() const { return bEnabled; }

    /** Turns it on or off; OnEnable or OnDisable runs at the start of the next step */
    void SetEnabled(bool bInEnabled) { bEnabled = bInEnabled; }

    /** When it runs in a step */
    [[nodiscard]] ETickGroup GetTickGroup() const { return TickGroup; }

    /** A number no other behavior of its world has had */
    [[nodiscard]] uint64 GetSerial() const { return Serial; }

protected:
    /** Constructor; derived behaviors set their tick group in theirs */
    MBehavior() = default;

    /** Sets when it runs in a step: in the constructor, before it is added */
    void SetTickGroup(ETickGroup InTickGroup) { TickGroup = InTickGroup; }

private:
    // The world attaches, starts, runs and removes behaviors
    friend class MWorld;

private: // Variables
    /** The entity it is on */
    MEntity Entity{};

    /** When it runs in a step */
    ETickGroup TickGroup = ETickGroup::PrePhysics;

    /** A number no other behavior of its world has had; 0 before it is added */
    uint64 Serial = 0;

    /** False while it is turned off: it does not start or run, but stays on its entity */
    MPROPERTY(EditAnywhere)
    bool bEnabled = true;

    /** True once OnSetup has run */
    bool bSetUp = false;

    /** True between OnEnable and OnDisable */
    bool bRunning = false;

    /** True once OnStart has run */
    bool bStarted = false;

    /** True once it was taken off its entity, until the world lets go of it */
    bool bRemoved = false;
};

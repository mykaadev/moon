#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"
#include "World/Types/WorldTypes.h"

// A script on one entity, such as a ship's controls; its MPROPERTY variables show in Details
class BBehavior
{
public: // Functions
    /** Virtual, so the world can destroy any behavior */
    virtual ~BBehavior() = default;

    /** Runs once when the entity is first active, before added behaviors start */
    virtual void OnSetup() {}

    /** Runs each time the behavior begins to run: after OnSetup, and when switched on */
    virtual void OnEnable() {}

    /** Runs once, before the behavior's first step, after its first OnEnable */
    virtual void OnStart() {}

    /** Runs once for each fixed step */
    virtual void OnFixedUpdate([[maybe_unused]] float FixedDeltaTime) {}

    /** Runs once for each frame, with real time */
    virtual void OnUpdate([[maybe_unused]] float DeltaTime) {}

    /** Runs each time the behavior stops running */
    virtual void OnDisable() {}

    /** Runs once when a set-up behavior goes: removed, its entity destroyed, or its world ended */
    virtual void OnDestroy() {}

    /** Runs after its values are set from outside its code; keep them in range */
    virtual void OnValidate() {}

    /** Runs when the world's origin moved by Offset, so kept locations must move too */
    virtual void OnOriginShifted([[maybe_unused]] const FVector& Offset) {}

    /** The entity it is on */
    [[nodiscard]] FEntity GetEntity() const { return Entity; }

    /** The world of its entity */
    [[nodiscard]] class MWorld& GetWorld() const { return *Entity.GetWorld(); }

    /** The first behavior of BehaviorType, or a derived type, on the same entity; else null */
    template <typename BehaviorType>
    [[nodiscard]] BehaviorType* FindBehavior() const
    {
        return Entity.FindBehavior<BehaviorType>();
    }

    /** False while it is turned off: it does not start or run, but stays on its entity */
    [[nodiscard]] bool IsEnabled() const { return bEnabled; }

    /** Turns it on or off; OnEnable or OnDisable runs at the start of the next step */
    void SetEnabled(bool bInEnabled);

    /** When it runs in a step */
    [[nodiscard]] ETickGroup GetTickGroup() const { return TickGroup; }

    /** A number no other behavior of its world has had */
    [[nodiscard]] uint64 GetSerial() const { return Serial; }

protected:
    /** Constructor; derived behaviors set their tick group in theirs */
    BBehavior() = default;

    /** Sets when it runs in a step: in the constructor, before it is added */
    void SetTickGroup(ETickGroup InTickGroup) { TickGroup = InTickGroup; }

private:
    // The world attaches, starts, runs and removes behaviors
    friend class MWorld;

private: // Variables
    /** The entity it is on */
    FEntity Entity;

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

    /** Whether its entity was active when the world last looked */
    bool bEntityActive = false;

    /** The world's count of activity changes when it last looked */
    uint64 ActivitySeen = 0;
};

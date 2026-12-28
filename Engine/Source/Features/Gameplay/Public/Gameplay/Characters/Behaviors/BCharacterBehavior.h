#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Types/TBehaviorEvent.h"

// Moves an entity as a character: walks, runs, jumps, falls, climbs steps and pushes bodies
class BCharacterBehavior final : public BBehavior
{
public: // Functions
    /** Constructor */
    BCharacterBehavior();

    //~ Begin BBehavior
    void OnSetup() override;
    void OnFixedUpdate(float FixedDeltaTime) override;
    void OnDisable() override;
    void OnOriginShifted(const FVector& Offset) override;
    //~ End BBehavior

    /** Goes along Direction in the world: full speed at length 1, slower when shorter */
    void Move(const FVector& Direction);

    /** Runs from now on, or walks */
    void SetRunning(bool bInRunning) { bRunning = bInRunning; }

    /** Jumps in the next step, or as it lands when that comes soon enough */
    void Jump();

    /** Throws it at InVelocity in centimeters per second; it leaves the ground when pointing up */
    void Launch(const FVector& InVelocity);

    /** Puts its feet at Location in the world at once and stops it, such as to start again */
    void Teleport(const FVector& Location);

    /** True while it stands on something */
    [[nodiscard]] bool IsOnGround() const { return bOnGround; }

    /** What it stands on; an invalid handle in the air */
    [[nodiscard]] FEntity GetGround() const { return Ground; }

    /** How fast it goes by itself, without what carries it, in centimeters per second */
    [[nodiscard]] const FVector& GetVelocity() const { return Velocity; }

public: // Variables
    /** Fires as it jumps */
    TBehaviorEvent<> OnJumped;

    /** Fires as it lands, with how fast it fell, in centimeters per second */
    TBehaviorEvent<float> OnLanded;

private: // Functions
    /** True when its entity has the capsule and the kinematic body it moves with */
    [[nodiscard]] bool HasBody() const;

    /** How far the ground took its feet since the last step, in centimeters */
    [[nodiscard]] FVector TakeGround(const FVector& Feet, float FixedDeltaTime, float& OutTurn);

    /** How fast it was asked to go, level, in centimeters per second */
    [[nodiscard]] FVector GetWantedVelocity() const;

    /** Speeds it up or slows it down toward where it was asked to go */
    void Steer(float FixedDeltaTime);

    /** Jumps when it was asked to and can, which gives true, else falls while in the air */
    bool JumpOrFall(float FixedDeltaTime);

    /** How it stands after the step, upright and turned toward where it goes */
    [[nodiscard]] FQuat Turn(const FQuat& Rotation, float GroundTurn, float FixedDeltaTime) const;

    /** Pushes the dynamic bodies among Touches that it walks into, and keeps up with them */
    void PushBodies(class SPhysics3DSubsystem& Physics, TArrayView<const struct FHit3D> Touches, float FixedDeltaTime);

    /** Remembers the ground it ended on, and fires the landing */
    void Land(FEntity NewGround, float FallSpeed);

private: // Variables
    /** How fast it walks, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Speed"), ClampMin(0.0f), Units("cm/s"))
    float WalkSpeed = 350.0f;

    /** How fast it runs, in centimeters per second */
    MPROPERTY(EditAnywhere, Category("Speed"), ClampMin(0.0f), Units("cm/s"))
    float RunSpeed = 650.0f;

    /** How quickly it changes its speed on the ground, in centimeters per second squared */
    MPROPERTY(EditAnywhere, Category("Speed"), ClampMin(0.0f), Units("cm/s\xC2\xB2"))
    float Acceleration = 4000.0f;

    /** How quickly it changes its speed in the air, in centimeters per second squared */
    MPROPERTY(EditAnywhere, Advanced, Category("Speed"), ClampMin(0.0f), Units("cm/s\xC2\xB2"))
    float AirAcceleration = 1200.0f;

    /** How fast it turns to where it goes, in degrees per second; 0 to never turn */
    MPROPERTY(EditAnywhere, Category("Speed"), ClampMin(0.0f), Units("\xC2\xB0/s"))
    float TurnRate = 720.0f;

    /** How high it jumps, in centimeters, at any gravity */
    MPROPERTY(EditAnywhere, Category("Jumping"), ClampMin(0.0f), Units("cm"))
    float JumpHeight = 130.0f;

    /** How long a jump still counts around a ledge or landing, in seconds */
    MPROPERTY(EditAnywhere, Advanced, Category("Jumping"), ClampMin(0.0f), Units("s"),
        Tooltip("A jump this late after a ledge, or this early before landing, still counts"))
    float JumpForgiveness = 0.1f;

    /** The tallest step it walks up, in centimeters */
    MPROPERTY(EditAnywhere, Category("Ground"), ClampMin(0.0f), Units("cm"))
    float StepHeight = 40.0f;

    /** The steepest slope it stands on, in degrees */
    MPROPERTY(EditAnywhere, Category("Ground"), ClampMin(0.0f), ClampMax(89.0f), Units("\xC2\xB0"))
    float MaxSlope = 46.0f;

    /** How hard it pushes the bodies it walks into, in kilograms times centimeters per second squared */
    MPROPERTY(EditAnywhere, Advanced, Category("Ground"), ClampMin(0.0f),
        Tooltip("The default slides a crate of up to about 150 kg"))
    float PushForce = 100000.0f;

    /** Where it was asked to go, level and at most 1 long */
    FVector WantedDirection;

    /** How fast it goes by itself, in centimeters per second */
    MPROPERTY(VisibleAnywhere, Transient, Category("Now"), Units("cm/s"), Tooltip("How fast it goes by itself. An animation graph can follow it"))
    FVector Velocity;

    /** How fast the ground takes it along, in centimeters per second */
    FVector GroundVelocity;

    /** What it stands on */
    FEntity Ground;

    /** Where the ground was after the last step */
    FTransform GroundPlace;

    /** How many times the ground had teleported by then */
    uint32 GroundTeleports = 0;

    /** How long since a jump was asked for, in seconds */
    float JumpAge = 0.0f;

    /** How long since it stood on the ground, in seconds */
    float AirTime = 0.0f;

    /** True while a jump that was asked for waits for the ground */
    bool bJumpAsked = false;

    /** True from landing until it jumps or is launched */
    bool bMayJump = false;

    /** True while it runs */
    bool bRunning = false;

    /** True while it stands on something */
    MPROPERTY(VisibleAnywhere, Transient, Category("Now"), Tooltip("True while it stands on something. An animation graph can follow it"))
    bool bOnGround = false;
};

#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"
#include "World/Solids/Types/FCharacterMove.h"
#include "World/Types/FScenePlane.h"
#include "World/Types/TBehaviorEvent.h"

// Moves an entity as a character: walks, runs, jumps, falls, climbs steps and pushes bodies. In a 2D scene it stays on the plane: seen from
// the side it walks left and right and jumps, and seen from above it walks in all directions
class BCharacterBehavior final : public BBehavior
{
public: // Functions
    /** Constructor */
    BCharacterBehavior();

    //~ Begin BBehavior
    void OnFixedUpdate(float FixedDeltaTime) override;
    void OnDisable() override;
    void OnOriginShifted(const FVector& Offset) override;
    //~ End BBehavior

    /** Goes along Direction in the world: full speed at length 1, slower when shorter. What does not lie on the ground, or on the plane of a 2D
     * scene, does not count */
    void Move(const FVector& Direction);

    /** Runs from now on, or walks */
    void SetRunning(bool bInRunning) { bRunning = bInRunning; }

    /** Jumps in the next step, or as it lands when that comes soon enough */
    void Jump();

    /** Falls through the platform that it stands on, when that is one way; on anything else nothing happens */
    void DropDown();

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
    /** Says once that it cannot move, and what it lacks */
    void WarnOfNoBody();

    /** How far the ground took its feet since the last step, in centimeters */
    [[nodiscard]] FVector TakeGround(const FVector& Feet, float FixedDeltaTime, float& OutTurn);

    /** How fast it was asked to go, level, in centimeters per second */
    [[nodiscard]] FVector GetWantedVelocity() const;

    /** Speeds it up or slows it down toward where it was asked to go */
    void Steer(float FixedDeltaTime);

    /** Jumps when it was asked to and can, which gives true, else falls while in the air, pulled GravityScale times as hard as other things */
    bool JumpOrFall(float GravityScale, float FixedDeltaTime);

    /** How it stands after the step, upright and turned toward where it goes */
    [[nodiscard]] FQuat Turn(const FQuat& Rotation, float GroundTurn, float FixedDeltaTime) const;

    /** Turns its picture in a 2D scene to where it goes: its Animator chooses the pictures of that direction, and a sprite alone is mirrored */
    void TurnPicture() const;

    /** Pushes the dynamic bodies among Touches that it walks into, and keeps up with them */
    void PushBodies(TArrayView<const FCharacterTouch> Touches, float FixedDeltaTime);

    /** Remembers the ground that Moved ended on, and fires the landing */
    void Land(const FCharacterMoved& Moved, float FallSpeed);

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
    MPROPERTY(EditAnywhere, Category("Speed"), ClampMin(0.0f), Units("\xC2\xB0/s"), Tooltip("0 for one that never turns, such as a 2D character seen from above with pictures for each direction. Seen from the side, only its picture turns"))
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

    /** The plane of the scene in this step */
    FScenePlane Plane;

    /** True once it said that it has no body */
    bool bWarned = false;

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

    /** True while it falls through a platform, and where its feet were on it */
    bool bDropsThrough = false;
    float DropHeight = 0.0f;

    /** True while it runs */
    bool bRunning = false;

    /** True while it stands on something */
    MPROPERTY(VisibleAnywhere, Transient, Category("Now"), Tooltip("True while it stands on something. An animation graph can follow it"))
    bool bOnGround = false;
};

#pragma once

#include "World/Solids/Interfaces/ICapsuleSpace.h"
#include "World/Solids/Types/FCharacterMove.h"

// Moves one character, a standing capsule, for one step: along walls, up steps and slopes, and down with the ground. It is the same in
// 2D and in 3D, as the physics only answers what is in the way
class MCharacterMover final
{
public: // Functions
    /** Constructor */
    MCharacterMover(const ICapsuleSpace& InSpace, const FCharacterMove& InMove);

    MCharacterMover(const MCharacterMover&) = delete;
    MCharacterMover& operator=(const MCharacterMover&) = delete;

    /** Moves the character for a step of DeltaTime, in seconds */
    [[nodiscard]] FCharacterMoved Run(float DeltaTime);

    /** The same where nothing is up or down, such as in a 2D scene seen from above */
    [[nodiscard]] FCharacterMoved RunWithoutGround(float DeltaTime);

private: // Types
    /** Where the capsule stands after it went down, and on what */
    struct FStand final
    {
        /** Where the middle of the capsule is, in centimeters */
        FVector Location;

        /** The ground */
        FCharacterTouch Ground;
    };

private: // Functions
    /** Walks for DeltaTime: along the ground, over steps, and down with the ground where it falls away */
    void Walk(float DeltaTime);

    /** Flies for DeltaTime: sideways, then up or down */
    void Fly(float DeltaTime);

    /** Walks up a step in the way of going by Delta from From */
    [[nodiscard]] TOptional<FStand> StepUp(const FVector& From, const FVector& Delta);

    /** Where the capsule ends going by Delta from From, sliding along what it meets */
    [[nodiscard]] FVector Slide(const FVector& From, const FVector& Delta, bool bWalking);

    /** Where the capsule stands going down by at most Distance from From; unset when no ground */
    [[nodiscard]] TOptional<FStand> Drop(const FVector& From, float Distance) const;

    /** The direction that the ground at Met faces */
    [[nodiscard]] FVector GetFacing(const FCharacterTouch& Met) const;

    /** True when the walking capsule at Place meets Plane as an upright wall */
    [[nodiscard]] bool IsWall(const FVector& Place, const FCapsulePlane& Plane) const;

    /** Gathers the planes of what the capsule overlaps at Place into Planes */
    void GatherPlanes(const FVector& Place, bool bWalking);

    /** Lets ceilings stop a move by Delta, but not press a standing character down through ground */
    void YieldCeilings(const FVector& Delta);

    /** Keeps what Planes pushed the capsule back from among the touches */
    void KeepTouches();

    /** The way nearest to Delta that Planes leave, which tells each how far it pushes */
    [[nodiscard]] FVector Solve(const FVector& Delta);

    /** Value without its part into the planes the capsule met last */
    [[nodiscard]] FVector Clip(const FVector& Value) const;

    /** Where it is now, for the caller */
    [[nodiscard]] FCharacterMoved GetMoved() const;

private: // Variables
    /** What is around the capsule */
    const ICapsuleSpace& Space;

    /** What was asked for */
    FCharacterMove Move;

    /** The least upward part of the direction of a surface it can stand on */
    float StandableUp = 0.0f;

    /** Where the middle of the capsule is, in centimeters */
    FVector Location;

    /** How fast it goes, in centimeters per second */
    FVector Velocity;

    /** What it stands on */
    FCharacterTouch Ground;

    /** What it ran into, each entity once */
    TArray<FCharacterTouch> Touches;

    /** The planes of what it overlapped at the last place it looked at */
    TArray<FCapsulePlane> Planes;
};

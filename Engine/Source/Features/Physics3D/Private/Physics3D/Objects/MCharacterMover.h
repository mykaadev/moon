#pragma once

#include "Physics3D/Libraries/LBox3DLibrary.h"
#include "Physics3D/Types/Physics3DTypes.h"

// Moves one character, a standing capsule, through the physics world for one step
class MCharacterMover final
{
public: // Types
    /** Something the capsule ran into, or stands on */
    struct FMet final
    {
        /** The shape, as a stored id; 0 for nothing */
        uint64 Shape = 0;

        /** Where they touch, in centimeters */
        FVector Point;

        /** The direction the shape's surface faces there, of length 1 */
        FVector Normal = FVector(0.0f, 0.0f, 1.0f);
    };

public: // Functions
    /** Constructor */
    MCharacterMover(b3WorldId InWorld, const FDoubleVector& InOrigin, uint64 InIgnoredBody, const FCharacterMove3D& InMove);

    MCharacterMover(const MCharacterMover&) = delete;
    MCharacterMover& operator=(const MCharacterMover&) = delete;

    /** Moves the character for a step of DeltaTime, in seconds */
    void Run(float DeltaTime);

    /** Where the middle of the capsule is, in centimeters */
    [[nodiscard]] const FVector& GetLocation() const { return Location; }

    /** How fast it goes, without what stopped it, in centimeters per second */
    [[nodiscard]] const FVector& GetVelocity() const { return Velocity; }

    /** What it stands on; its shape is 0 in the air */
    [[nodiscard]] const FMet& GetGround() const { return Ground; }

    /** What it ran into, each shape once */
    [[nodiscard]] const TArray<FMet>& GetTouches() const { return Touches; }

private: // Types
    /** Where the capsule stands after it went down, and on what */
    struct FStand final
    {
        /** Where the middle of the capsule is, in centimeters */
        FVector Location;

        /** The ground */
        FMet Ground;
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
    [[nodiscard]] FVector GetFacing(const FMet& Met) const;

    /** True when the walking capsule at Place meets Met as an upright wall */
    [[nodiscard]] bool IsWall(const FVector& Place, const FMet& Met) const;

    /** Gathers the planes of what the capsule overlaps at Place into Planes */
    void GatherPlanes(const FVector& Place, bool bWalking);

    /** Lets ceilings stop a move by Delta, but not press a standing character down through ground */
    void YieldCeilings(const FVector& Delta);

    /** Keeps what Planes pushed the capsule back from among the touches */
    void KeepTouches();

    /** Value without its part into the planes the capsule met last */
    [[nodiscard]] FVector Clip(const FVector& Value) const;

    /** Adds the planes of one shape to the mover Context points to; Box3D calls it */
    static bool OnPlanes(b3ShapeId Shape, const b3PlaneResult* Results, int Count, void* Context);

private: // Variables
    /** The physics world */
    b3WorldId World;

    /** Where the engine's origin is in the physics world, in meters */
    FDoubleVector Origin;

    /** The character's own body, as a stored id; 0 for none */
    uint64 IgnoredBody = 0;

    /** What was asked for */
    FCharacterMove3D Move;

    /** The capsule around its middle, in meters */
    b3Capsule Capsule = b3Capsule();

    /** The shapes on the layers that stop it */
    b3QueryFilter Filter = b3QueryFilter();

    /** The least upward part of the direction of a surface it can stand on */
    float StandableUp = 0.0f;

    /** Where the middle of the capsule is, in centimeters */
    FVector Location;

    /** How fast it goes, in centimeters per second */
    FVector Velocity;

    /** What it stands on */
    FMet Ground;

    /** What it ran into, each shape once */
    TArray<FMet> Touches;

    /** The planes of what it overlapped at the last place it looked at */
    TArray<b3CollisionPlane> Planes;

    /** What each of Planes belongs to, with the direction its surface really faces */
    TArray<FMet> PlaneSources;
};

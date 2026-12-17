#pragma once

#include "Physics3D/Library/FBox3D.h"
#include "Physics3D/Physics3DTypes.h"

// Moves one character, a standing capsule, through the physics world for one step: it slides along
// what it meets, walks up and down steps and slopes, and finds the ground under it. Made for one
// move, then thrown away. The shapes it met and the ground are stored ids
//
//     MCharacterMover Mover(World, Origin, IgnoredBody, Move);
//     Mover.Run(DeltaTime);
//     ... Mover.GetLocation(), Mover.GetGround() ...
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

    /** Flies for DeltaTime: sideways, then up or down, and lands on ground it comes down to or flies into */
    void Fly(float DeltaTime);

    /** Walks up a step in the way of going by Delta from From; unset when there is none it can climb and stand on */
    [[nodiscard]] TOptional<FStand> StepUp(const FVector& From, const FVector& Delta);

    /** Where the capsule ends when it goes by Delta from From and slides along what it meets. Walking, it meets a
     *  surface too steep to stand on as an upright wall, so it never climbs it. Keeps the planes it met last */
    [[nodiscard]] FVector Slide(const FVector& From, const FVector& Delta, bool bWalking);

    /** Where the capsule stands when it goes down by at most Distance from From; unset when there is no ground it can
     *  stand on */
    [[nodiscard]] TOptional<FStand> Drop(const FVector& From, float Distance) const;

    /** The direction that the ground at Met faces. A round foot on an edge is touched at a slant, whatever the edge
     *  belongs to, so this is the direction of the face just past the edge */
    [[nodiscard]] FVector GetFacing(const FMet& Met) const;

    /** True when the walking capsule at Place meets Met as an upright wall: too steep to stand on, or the edge of a
     *  step that is too tall */
    [[nodiscard]] bool IsWall(const FVector& Place, const FMet& Met) const;

    /** Gathers the planes of what the capsule overlaps at Place into Planes */
    void GatherPlanes(const FVector& Place, bool bWalking);

    /** Lets the ceilings among Planes stop a move by Delta, but not press a character that stands on the ground down
     *  through it, as a lift that comes down on it would */
    void YieldCeilings(const FVector& Delta);

    /** Keeps what Planes pushed the capsule back from among the touches */
    void KeepTouches();

    /** Value without its part into the planes the capsule met last. Ground met while walking takes nothing away */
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

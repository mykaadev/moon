#pragma once

#include "Core/Math/Types/FTransform.h"
#include "World/Solids/Types/FCharacterMove.h"
#include "World/Types/FEntity.h"

// Where a line meets something solid
struct FSolidHit final
{
    /** What it meets */
    FEntity Entity;

    /** Where, and the way that the surface faces there, of length 1 */
    FVector Point;
    FVector Normal;

    /** How far that is from the start of the line, in centimeters */
    float Distance = 0.0f;
};

// Something solid with a simple shape: a ball, a capsule or a box. In a 2D scene it reaches far to both sides of the plane, so a circle is a
// capsule that points off the plane
struct FSolidBody final
{
    /** What it belongs to */
    FEntity Entity;

    /** Where its middle was before the last step and is after it, with its turn and without a scale */
    FTransform Before;
    FTransform Now;

    /** Half the size of a box; zero for what is round */
    FVector HalfSize;

    /** The radius of a ball or a capsule, and how far the two ends of a capsule are from its middle along Z, in centimeters */
    float Radius = 0.0f;
    float HalfLength = 0.0f;
};

// What is solid in a world, such as the colliders of its physics, and how one moves through it. Several threads can ask it at once, while no
// step runs
class ISolids
{
public: // Functions
    /** Virtual, so that whoever has solid things can be destroyed */
    virtual ~ISolids() = default;

    /** The first solid thing on the way From to To; none that From is inside */
    [[nodiscard]] virtual TOptional<FSolidHit> FindSolid(const FVector& From, const FVector& To) const = 0;

    /** Where the way From to To meets the last solid thing that does not move by itself, such as the ground under a house */
    [[nodiscard]] virtual TOptional<FVector> FindLastStill(const FVector& From, const FVector& To) const = 0;

    /** A number for what is near the box from Min to Max and does not move by itself. It is another one when some of it came, went or
     * moved. Quick, to tell whether something has to be looked at again */
    [[nodiscard]] virtual uint64 GetStillNumber(const FVector& Min, const FVector& Max) const = 0;

    /** False when nothing solid comes close to the box from Min to Max. Quicker than any line, to leave many of them out at once */
    [[nodiscard]] virtual bool MayHaveSolid(const FVector& Min, const FVector& Max) const = 0;

    /** True when something solid is in the box from Min to Max */
    [[nodiscard]] virtual bool HasSolid(const FVector& Min, const FVector& Max) const { return MayHaveSolid(Min, Max); }

    /** Adds the solid things in World that come close to the box from Min to Max and have a simple shape, so not the ground or a mesh. Those of
     * a 2D scene are there while the scene is edited too, when no physics runs */
    virtual void AddBodies(class MWorld&, const FVector&, const FVector&, TArray<FSolidBody>&) const {}

    /** The capsule that Entity walks with; unset when it has none here, or no body that it moves itself */
    [[nodiscard]] virtual TOptional<FCharacterBody> FindCharacterBody(FEntity) const { return {}; }

    /** Where a character ends up for Move over DeltaTime seconds; it changes nothing */
    [[nodiscard]] virtual FCharacterMoved MoveCharacter(const FCharacterMove& Move, float) const { return FCharacterMoved(Move.Location, Move.Velocity); }

    /** Pushes Entity along Direction until it goes at Speed, with no more than MostImpulse, in kilograms times centimeters per second. Gives how
     * fast it went that way before; unset for what nothing pushes */
    virtual TOptional<float> Push(FEntity, const FVector&, float, float) { return {}; }
};

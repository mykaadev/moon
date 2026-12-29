#pragma once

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

// What is solid in a world, such as the colliders of its physics. Several threads can ask it at once, while no step runs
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
};

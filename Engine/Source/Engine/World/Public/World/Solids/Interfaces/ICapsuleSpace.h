#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// A surface that a capsule is close to or inside of
struct FCapsulePlane final
{
    /** What it belongs to */
    FEntity Entity;

    /** Where they touch, from the middle of the capsule, in centimeters */
    FVector Point;

    /** The direction the surface faces there, of length 1 */
    FVector Facing;

    /** The direction that it pushes the capsule to, of length 1, and how far that is needed, in centimeters */
    FVector Normal;
    float Depth = 0.0f;

    /** The farthest that it may push, in centimeters */
    float MostPush = 1.0e30f;

    /** How far it pushed in the last move, in centimeters */
    float Push = 0.0f;

    /** True when it takes the speed that goes into it */
    bool bStops = true;
};

// What a capsule that goes down meets first
struct FCapsuleHit final
{
    /** What it is */
    FEntity Entity;

    /** Where they touch, in centimeters in the world, and the direction the surface faces there */
    FVector Point;
    FVector Normal;

    /** How much of the way was free, from 0 to 1 */
    float Fraction = 1.0f;
};

// The few questions that MCharacterMover asks a physics about one capsule and all that stops it. Each physics answers them in its own way
class ICapsuleSpace
{
public: // Functions
    /** Virtual, so that a space can be destroyed */
    virtual ~ICapsuleSpace() = default;

    /** Adds the surfaces near the capsule when its middle is at Place */
    virtual void GatherPlanes(const FVector& Place, TArray<FCapsulePlane>& Out) const = 0;

    /** How much of the way Delta from Place is free for the capsule, from 0 to 1 */
    [[nodiscard]] virtual float CastCapsule(const FVector& Place, const FVector& Delta) const = 0;

    /** What a ball of Radius meets first on the way Delta from From; a line when Radius is 0 */
    [[nodiscard]] virtual TOptional<FCapsuleHit> CastBall(const FVector& From, const FVector& Delta, float Radius) const = 0;
};

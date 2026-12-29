#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// The standing capsule that an entity walks with. Seen from above in 2D it is a circle
struct FCharacterBody final
{
    /** The radius of the capsule, and its height from end to end, in centimeters */
    float Radius = 35.0f;
    float Height = 180.0f;

    /** Where its middle is from the entity, turned with it, in centimeters */
    FVector Offset;

    /** How strongly the gravity of the scene pulls it */
    float GravityScale = 1.0f;
};

// How a character wants to move in one step, for ISolids::MoveCharacter
struct FCharacterMove final
{
    /** The character, whose own collider the move leaves out */
    FEntity Character;

    /** Where the middle of the capsule is, in centimeters in the world */
    FVector Location;

    /** The radius of the capsule, in centimeters */
    float Radius = 35.0f;

    /** The height of the capsule from end to end, in centimeters */
    float Height = 180.0f;

    /** How fast it wants to go, in centimeters per second; on the ground only the level part counts */
    FVector Velocity;

    /** How far what it stands on moved since the last step, in centimeters; it goes along first */
    FVector Carried;

    /** True when it stands on the ground: it then follows slopes and steps rather than flying off them */
    bool bOnGround = false;

    /** True while it goes down through what is one way, rather than stand on it */
    bool bDropsThrough = false;

    /** The tallest step it walks up, or down without falling, in centimeters */
    float StepHeight = 40.0f;

    /** The steepest slope it stands on, in degrees; it slides off a steeper one */
    float MaxSlope = 45.0f;

    /** The collider layers of 3D physics that stop it, a mask of layer bits */
    uint64 Layers = ~uint64{0};
};

// Something that a character ran into, or stands on
struct FCharacterTouch final
{
    /** What it is; an invalid handle for nothing */
    FEntity Entity;

    /** Where they touch, in centimeters in the world */
    FVector Point;

    /** The direction its surface faces there, of length 1 */
    FVector Normal = FVector(0.0f, 0.0f, 1.0f);
};

// Where a character ended up after one step
struct FCharacterMoved final
{
    /** Where the middle of the capsule is, in centimeters in the world */
    FVector Location;

    /** How fast it goes, without what walls and the ground stopped */
    FVector Velocity;

    /** True when it stands. In a 2D scene seen from above it always does, on nothing */
    bool bOnGround = false;

    /** What it stands on */
    FCharacterTouch Ground;

    /** What it ran into on the way, each entity once */
    TArray<FCharacterTouch> Touches;
};

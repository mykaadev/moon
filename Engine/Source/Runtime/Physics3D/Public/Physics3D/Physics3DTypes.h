#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"

// Two bodies that began to touch during a step, or a body that went into a sensor
struct FContact3D final
{
    /** One of them; the sensor, when there is one */
    MEntity A;

    /** The other */
    MEntity B;

    /** Where they touch, in centimeters in the world; for a sensor, where the body is */
    FVector Point;

    /** The direction from A to B where they touch, of length 1 */
    FVector Normal;
};

// A touch as one of the two entities sees it
struct FTouch3D final
{
    /** The other entity */
    MEntity Other;

    /** Where they touch, in centimeters in the world; for a sensor, where the body is */
    FVector Point;

    /** The direction from this entity to the other where they touch, of length 1 */
    FVector Normal;
};

// What a ray or a moving shape hit first
struct FHit3D final
{
    /** The entity whose collider it hit */
    MEntity Entity;

    /** Where it hit, in centimeters in the world; for a moving shape, the point the two touch */
    FVector Point;

    /** The direction the hit surface faces there, of length 1 */
    FVector Normal;

    /** How far the ray or the shape went before the hit, in centimeters */
    float Distance = 0.0f;
};

// A grid of heights from a 16-bit grayscale image: 0 is the lowest height, 65535 the highest
struct FHeightMap3D final
{
    /** Samples along each row: the image's width */
    int32 Columns = 0;

    /** Rows of samples: the image's height */
    int32 Rows = 0;

    /** The samples, row after row, from the image's top row */
    TArray<uint16> Samples;
};

// How a body moves
enum class EBody3DType : uint8
{
    Static,    // Never moves; others bump into it, such as walls and the ground
    Kinematic, // Moves at its velocity, pushes dynamic bodies, and nothing pushes it back
    Dynamic,   // Moves at its velocity, falls, and bounces off what it touches
};

// The shape of a collider
enum class ECollider3DShape : uint8
{
    Sphere,      // A ball of Radius
    Box,         // A box of Size
    Capsule,     // A cylinder with round ends, of Radius, standing Height tall along the entity's up axis
    ConvexHull,  // The tightest convex shape around the points of Mesh
    HeightField, // Ground from the 16-bit grayscale image HeightMap, Size across, between the heights of HeightRange; always static
};

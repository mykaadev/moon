#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// Two bodies that began to touch during a step, or a body that went into a sensor
struct FContact3D final
{
    /** Constructor */
    FContact3D() = default;

    /** Constructor */
    FContact3D(FEntity InA, FEntity InB, const FVector& InPoint, const FVector& InNormal)
        : A(InA),
          B(InB),
          Point(InPoint),
          Normal(InNormal)
    {
    }

    /** One of them; the sensor, when there is one */
    FEntity A;

    /** The other */
    FEntity B;

    /** Where they touch, in centimeters in the world; for a sensor, where the body is */
    FVector Point;

    /** The direction from A to B where they touch, of length 1 */
    FVector Normal;
};

// A touch as one of the two entities sees it
struct FTouch3D final
{
    /** Constructor */
    FTouch3D() = default;

    /** Constructor */
    FTouch3D(FEntity InOther, const FVector& InPoint, const FVector& InNormal)
        : Other(InOther),
          Point(InPoint),
          Normal(InNormal)
    {
    }

    /** The other entity */
    FEntity Other;

    /** Where they touch, in centimeters in the world; for a sensor, where the body is */
    FVector Point;

    /** The direction from this entity to the other where they touch, of length 1 */
    FVector Normal;
};

// What a ray or a moving shape hit first
struct FHit3D final
{
    /** The entity whose collider it hit */
    FEntity Entity;

    /** Where it hit, in centimeters in the world; for a moving shape, the point the two touch */
    FVector Point;

    /** The direction the hit surface faces there, of length 1 */
    FVector Normal;

    /** How far the ray or the shape went before the hit, in centimeters */
    float Distance = 0.0f;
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
    Mesh, // The collision that the mesh's art gives: its collision pieces, else its triangles when static and its hull when it moves
    HeightField, // Ground from the 16-bit grayscale image HeightMap, Size across, between the heights of HeightRange; always static
};

// How a Joint 3D holds two bodies together
enum class EJoint3DType : uint8
{
    Fixed, // Holds them as they are, as if glued
    Hinge, // Lets them turn about one axis through the joint, such as a door or a lid
};

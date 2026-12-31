#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// Two bodies that began to touch during a step, or a body that went into a sensor
struct FContact2D final
{
    /** Constructor */
    FContact2D() = default;

    /** Constructor */
    FContact2D(FEntity InA, FEntity InB, FVector2 InPoint, FVector2 InNormal)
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

    /** Where they touch, in centimeters on the 2D plane; for a sensor, where the body is */
    FVector2 Point;

    /** The direction from A to B where they touch, of length 1, on the 2D plane */
    FVector2 Normal;
};

// A touch as one of the two entities sees it
struct FTouch2D final
{
    /** Constructor */
    FTouch2D() = default;

    /** Constructor */
    FTouch2D(FEntity InOther, FVector2 InPoint, FVector2 InNormal)
        : Other(InOther),
          Point(InPoint),
          Normal(InNormal)
    {
    }

    /** The other entity */
    FEntity Other;

    /** Where they touch, in centimeters on the 2D plane; for a sensor, where the body is */
    FVector2 Point;

    /** The direction from this entity to the other where they touch, of length 1, on the 2D plane */
    FVector2 Normal;
};

// What a ray hit first
struct FHit2D final
{
    /** The entity whose collider it hit */
    FEntity Entity;

    /** Where it hit, in centimeters on the 2D plane */
    FVector2 Point;

    /** The direction the hit surface faces there, of length 1 */
    FVector2 Normal;

    /** How far the ray went before the hit, in centimeters */
    float Distance = 0.0f;
};

// How a body moves
enum class EBody2DType : uint8
{
    Static,    // Never moves; others bump into it, such as walls
    Kinematic, // Moves at its velocity, pushes dynamic bodies, and nothing pushes it back
    Dynamic,   // Moves at its velocity, and bounces off what it touches
};

// The shape of a collider
enum class ECollider2DShape : uint8
{
    Circle,  // A circle of Radius
    Box,     // A rectangle of Size
    Capsule, // A rectangle with round ends, of Radius, standing Height tall, such as a character
    Polygon, // The outline of Points, such as a hill
};

// How a Joint 2D holds two bodies together
enum class EJoint2DType : uint8
{
    Fixed, // Holds them as they are, as if glued
    Hinge, // Lets them turn about the joint, such as a door, a chain or a wheel
};

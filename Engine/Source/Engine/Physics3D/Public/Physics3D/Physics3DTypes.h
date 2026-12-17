#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"

// Two bodies that began to touch during a step, or a body that went into a sensor
struct FContact3D final
{
    /** Constructor */
    FContact3D() = default;

    /** Constructor */
    FContact3D(MEntity InA, MEntity InB, const FVector& InPoint, const FVector& InNormal)
        : A(InA),
          B(InB),
          Point(InPoint),
          Normal(InNormal)
    {
    }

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
    /** Constructor */
    FTouch3D() = default;

    /** Constructor */
    FTouch3D(MEntity InOther, const FVector& InPoint, const FVector& InNormal)
        : Other(InOther),
          Point(InPoint),
          Normal(InNormal)
    {
    }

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

// How a character, a standing capsule, wants to move in one step, for MPhysics3D::MoveCharacter
struct FCharacterMove3D final
{
    /** The character, whose own collider the move leaves out */
    MEntity Character;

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

    /** The tallest step it walks up, or down without falling, in centimeters */
    float StepHeight = 40.0f;

    /** The steepest slope it stands on, in degrees; it slides off a steeper one */
    float MaxSlope = 45.0f;

    /** The collider layers that stop it, a mask of layer bits */
    uint64 Layers = ~uint64{0};
};

// Where a character ended up after one step
struct FCharacterMoved3D final
{
    /** Where the middle of the capsule is, in centimeters in the world */
    FVector Location;

    /** How fast it goes, without what walls, ceilings and the ground stopped, in centimeters per second */
    FVector Velocity;

    /** What it stands on; an invalid handle in the air */
    MEntity Ground;

    /** The direction the ground faces, of length 1; up in the air */
    FVector GroundNormal = FVector(0.0f, 0.0f, 1.0f);

    /** What it ran into on the way, each entity once, with the direction its surface faces. Distance stays 0 */
    TArray<FHit3D> Touches;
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

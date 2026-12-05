#pragma once

#include "CoreMinimal.h"
#include "Physics3D/Components/Physics3DComponents.h"

#include <box3d/box3d.h>

// Between the engine's measures and the physics': centimeters and meters, degrees and
// radians, positions relative to the engine's origin and world positions in double precision.
// Both use the same axes, X forward, Y right and Z up, and the same rotations
class FBox3D final
{
public: // Types
    /** What a cast keeps while Box3D runs it */
    struct FCast
    {
        /** The body whose shapes the cast leaves out, as a stored id; 0 for none */
        uint64 IgnoredBody = 0;

        /** True once the cast hit something */
        bool bHit = false;

        /** The closest hit so far: the shape, where, which way, and how far along, from 0 to 1 */
        b3ShapeId Shape = b3_nullShapeId;
        b3Pos Point{};
        b3Vec3 Normal{};
        float Fraction = 1.0f;
    };

public: // Functions
    FBox3D() = delete;

    /** A vector in centimeters, in meters */
    [[nodiscard]] static b3Vec3 ToMeters(const FVector& Value);

    /** A vector in meters, in centimeters */
    [[nodiscard]] static FVector FromMeters(b3Vec3 Value);

    /** The same direction, without changing its length */
    [[nodiscard]] static FVector FromDirection(b3Vec3 Direction) { return {Direction.x, Direction.y, Direction.z}; }

    /** The world position of Location, in centimeters from the engine's origin, which is at Origin in meters */
    [[nodiscard]] static b3Pos ToPosition(const double (&Origin)[3], const FVector& Location);

    /** The location of Position, in centimeters from the engine's origin, which is at Origin in meters */
    [[nodiscard]] static FVector FromPosition(const double (&Origin)[3], b3Pos Position);

    /** The same rotation */
    [[nodiscard]] static b3Quat ToQuat(const FQuat& Rotation);

    /** The same rotation */
    [[nodiscard]] static FQuat FromQuat(b3Quat Rotation);

    /** The rotation that turns the up axis to Axis, for a joint frame whose z axis is Axis; Up when Axis is zero */
    [[nodiscard]] static b3Quat GetFrameAlong(const FVector& Axis);

    /** A turning speed about the world's axes in degrees per second, in radians per second */
    [[nodiscard]] static b3Vec3 ToRadians(const FVector& DegreesPerSecond);

    /** A turning speed about the world's axes in radians per second, in degrees per second */
    [[nodiscard]] static FVector FromRadians(b3Vec3 RadiansPerSecond);

    /**
     * Collider with Scale in its numbers: the offset, a box's or a height field's size and a
     * height field's heights take each axis; a ball's radius takes the smallest axis, a capsule's
     * the smaller of X and Y and its height Z. A Mesh collider is returned as it is
     */
    [[nodiscard]] static FCollider3DComponent GetScaledCollider(const FCollider3DComponent& Collider, const FVector& Scale);

    /** True when Collider is a ball or a capsule that Scale stretches, which it can only follow in part */
    [[nodiscard]] static bool IsStretched(const FCollider3DComponent& Collider, const FVector& Scale);

    /**
     * Where the body of an entity at Placed goes, with Collider, already scaled. A height field lies in the
     * physics on its own x and z axes, from its corner, so its body sits at the field's back
     * right corner, turned to lay the field on the entity's forward and right axes
     */
    [[nodiscard]] static b3WorldTransform GetBodyPlacement(const double (&Origin)[3], const FTransform& Placed, const TOptional<FCollider3DComponent>& Collider);

    /** The physics' kind of body for Settings and Collider; static without settings, and always for a height field */
    [[nodiscard]] static b3BodyType GetType(const TOptional<FBody3DComponent>& Settings, const TOptional<FCollider3DComponent>& Collider);

    /** The user data that names the entity with the number Number */
    [[nodiscard]] static void* ToUserData(uint32 Number);

    /** The number of the entity that user data UserData names */
    [[nodiscard]] static uint32 FromUserData(void* UserData);

    /** Keeps the closest hit of a ray or a shape cast that is not a sensor or a shape of the ignored body; Box3D calls it */
    static float OnCastHit(b3ShapeId Shape, b3Pos Point, b3Vec3 Normal, float Fraction, uint64_t Material, int Triangle, int Child, void* Context);

    /** The filter of a cast or an overlap that meets the shapes on Layers, a mask of layer bits */
    [[nodiscard]] static b3QueryFilter GetQueryFilter(uint64 Layers);

    /** Adds each shape that a query overlaps to the stored shape ids that Context points to, but sensors; Box3D calls it */
    static bool OnOverlap(b3ShapeId Shape, void* Context);
};

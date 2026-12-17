#pragma once

#include "CoreMinimal.h"
#include "Images/Data/FGrayImage.h"
#include "Meshes/Data/FMeshData.h"
#include "Physics3D/Components/Physics3DComponents.h"

#include <box3d/box3d.h>

/** The log category of the 3D physics */
inline constexpr FLogCategory LogPhysics3D = FLogCategory("Physics3D");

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
        b3Pos Point = b3Pos();
        b3Vec3 Normal = b3Vec3();
        float Fraction = 1.0f;
    };

public: // Functions
    FBox3D() = delete;

    /** A length in centimeters, in meters */
    [[nodiscard]] static float ToMeters(float Centimeters);

    /** A vector in centimeters, in meters */
    [[nodiscard]] static b3Vec3 ToMeters(const FVector& Value);

    /** A length in meters, in centimeters */
    [[nodiscard]] static float FromMeters(float Meters);

    /** A vector in meters, in centimeters */
    [[nodiscard]] static FVector FromMeters(b3Vec3 Value);

    /** The same direction, without changing its length */
    [[nodiscard]] static FVector FromDirection(b3Vec3 Direction) { return FVector(Direction.x, Direction.y, Direction.z); }

    /** The same direction, or the same scale, without changing its length */
    [[nodiscard]] static b3Vec3 ToDirection(const FVector& Direction)
    {
        return b3Vec3(Direction.X, Direction.Y, Direction.Z);
    }

    /** An offset in centimeters, in meters in double precision, to move the origin by */
    [[nodiscard]] static FDoubleVector ToWorldMeters(const FVector& Offset);

    /** The world position of Location, in centimeters from the engine's origin, which is at Origin in meters */
    [[nodiscard]] static b3Pos ToPosition(const FDoubleVector& Origin, const FVector& Location);

    /** The location of Position, in centimeters from the engine's origin, which is at Origin in meters */
    [[nodiscard]] static FVector FromPosition(const FDoubleVector& Origin, b3Pos Position);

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

    /** True when Collider is a ball or a capsule that Scale stretches, which it can only follow in part */
    [[nodiscard]] static bool IsStretched(const FCollider3DComponent& Collider, const FVector& Scale);

    /** True when Scale's axes differ in size by more than a hundredth, so a round shape cannot follow it */
    [[nodiscard]] static bool IsUneven(const FVector& Scale);

    /**
     * Where the body of an entity at Placed goes, with Collider, already scaled. A height field
     * lies in the physics on its own x and z axes, from its corner, so its body sits at the
     * field's back right corner, turned to lay the field on the entity's forward and right axes
     */
    [[nodiscard]] static b3WorldTransform GetBodyPlacement(
        const FDoubleVector& Origin, const FTransform& Placed, const TOptional<FCollider3DComponent>& Collider);

    /**
     * The definition of the body of the entity numbered Number at Placed, with Settings and
     * Collider, already scaled; a wheel's body may turn fast
     */
    [[nodiscard]] static b3BodyDef MakeBodyDef(const FDoubleVector& Origin, const FTransform& Placed, uint32 Number,
        const TOptional<FBody3DComponent>& Settings, const TOptional<FCollider3DComponent>& Collider, bool bWheel);

    /**
     * The definition of Wheel's joint, named by the entity numbered Number, from the body Own at
     * Placed to its parent's body Parent at ParentPlaced: it springs along the parent's up axis
     * and turns about its right axis, from where the wheel is now
     */
    [[nodiscard]] static b3WheelJointDef MakeWheelJointDef(const FWheel3DComponent& Wheel, uint32 Number, b3BodyId Own,
        const FTransform& Placed, b3BodyId Parent, const FTransform& ParentPlaced);

    /** Wheel's steering angle, in radians, within its largest one */
    [[nodiscard]] static float GetSteering(const FWheel3DComponent& Wheel);

    /** The physics' type of body for Settings and Collider; static without settings, and always for a height field */
    [[nodiscard]] static b3BodyType GetType(
        const TOptional<FBody3DComponent>& Settings, const TOptional<FCollider3DComponent>& Collider);

    /** True when a Mesh collider whose art gives no pieces collides on the mesh's triangles, on a body of Type: a static body that is not a sensor. Any other collides on one hull */
    [[nodiscard]] static bool UsesTriangles(b3BodyType Type, bool bSensor) { return Type == b3_staticBody && !bSensor; }

    /** The shapes of the body Id */
    [[nodiscard]] static TArray<b3ShapeId> GetShapes(b3BodyId Id);

    /** Adds a ball to the body Id, as Shape describes it, when Start and End are the same, else a capsule between them; all in meters */
    static void AddRoundShape(b3BodyId Id, const b3ShapeDef& Shape, b3Vec3 Start, b3Vec3 End, float Radius);

    /** The joints on the body Id */
    [[nodiscard]] static TArray<b3JointId> GetJoints(b3BodyId Id);

    /** The user data that names the entity with the number Number */
    [[nodiscard]] static void* ToUserData(uint32 Number);

    /** The number of the entity that user data UserData names */
    [[nodiscard]] static uint32 FromUserData(void* UserData);

    /** True when Shape stops what moves: not a sensor, nor a shape of the body IgnoredBody, a stored id */
    [[nodiscard]] static bool Stops(b3ShapeId Shape, uint64 IgnoredBody);

    /** The first shape in World that stops Proxy, or a ray when it is null, on its way from From by Path, in centimeters */
    [[nodiscard]] static FCast Cast(b3WorldId World, const FDoubleVector& Origin, const FVector& From, const FVector& Path,
        const b3ShapeProxy* Proxy, const b3QueryFilter& Filter, uint64 IgnoredBody);

    /** Keeps the closest hit of a ray or a shape cast that is not a sensor or a shape of the ignored body; Box3D calls it */
    static float OnCastHit(b3ShapeId Shape, b3Pos Point, b3Vec3 Normal, float Fraction, uint64_t Material, int Triangle,
        int Child, void* Context);

    /** The filter of a cast or an overlap that meets the shapes on Layers, a mask of layer bits */
    [[nodiscard]] static b3QueryFilter GetQueryFilter(uint64 Layers);

    /** Adds each shape that a query overlaps to the stored shape ids that Context points to, but sensors; Box3D calls it */
    static bool OnOverlap(b3ShapeId Shape, void* Context);

    /** Sets on the body Id each setting that differs between Old and New; the velocities only when New is set */
    static void SetChangedSettings(
        b3BodyId Id, const TOptional<FBody3DComponent>& Old, const TOptional<FBody3DComponent>& New);

    /** Sets on the wheel joint Joint what gameplay drives a wheel with, where it differs between Old and New, Steering in radians */
    static void SetChangedWheelDrive(
        b3JointId Joint, const FWheel3DComponent& Old, const FWheel3DComponent& New, float Steering);

    /** Sets on the hinge Joint what gameplay drives a hinge with, where it differs between Old and New */
    static void SetChangedHingeDrive(b3JointId Joint, const FJoint3DComponent& Old, const FJoint3DComponent& New);

    /** The share of their density that the shapes of the body Id keep, so its rotational inertia fits Box3D's single precision; 1 when it fits */
    [[nodiscard]] static double GetInertiaDensityScale(b3BodyId Id);

    /** The convex hull around Points, in centimeters, with as many corners as Box3D takes; null when the points are flat */
    [[nodiscard]] static b3HullData* MakeHull(TArrayView<const FVector> Points);

    /** The triangles of Mesh's body, or of its part Part, with split corners joined; null when every one is flat */
    [[nodiscard]] static b3MeshData* MakeTriangles(const FMeshData& Mesh, int32 Part);

    /** The height field of Map, sized and ranged as Collider says, its holes included */
    [[nodiscard]] static b3HeightFieldData* MakeHeightField(
        const FGrayImage& Map, const FCollider3DComponent& Collider);

    /** Where the shapes of Event touch, the middle of the deepest manifold's points, and the normal from A to B */
    static void GetTouchPlace(const b3ContactBeginTouchEvent& Event, b3Pos& OutPoint, b3Vec3& OutNormal);
};

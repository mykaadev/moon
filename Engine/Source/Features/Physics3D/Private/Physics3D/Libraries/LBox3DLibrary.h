#pragma once

#include "Assets/Images/Types/FGrayImage.h"
#include "Assets/Meshes/Types/FMeshData.h"
#include "Core/CoreMinimal.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Components/CJoint3DComponent.h"
#include "Physics3D/Components/CWheel3DComponent.h"

#include <box3d/box3d.h>

/** The log category of the 3D physics */
inline constexpr FLogCategory LogPhysics3D = FLogCategory("Physics3D");

// Converts between the engine's measures and the physics': units, angles, origin, axes
class LBox3DLibrary final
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
    LBox3DLibrary() = delete;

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

    /** The world position of Location, in centimeters from the engine's origin */
    [[nodiscard]] static b3Pos ToPosition(const FDoubleVector& Origin, const FVector& Location);

    /** The location of Position, in centimeters from the engine's origin, which is at Origin in meters */
    [[nodiscard]] static FVector FromPosition(const FDoubleVector& Origin, b3Pos Position);

    /** The same rotation */
    [[nodiscard]] static b3Quat ToQuat(const FQuat& Rotation);

    /** The same rotation */
    [[nodiscard]] static FQuat FromQuat(b3Quat Rotation);

    /** The rotation that turns the up axis to Axis */
    [[nodiscard]] static b3Quat GetFrameAlong(const FVector& Axis);

    /** A turning speed about the world's axes in degrees per second, in radians per second */
    [[nodiscard]] static b3Vec3 ToRadians(const FVector& DegreesPerSecond);

    /** A turning speed about the world's axes in radians per second, in degrees per second */
    [[nodiscard]] static FVector FromRadians(b3Vec3 RadiansPerSecond);

    /** True when Collider is a ball or capsule that Scale stretches */
    [[nodiscard]] static bool IsStretched(const CCollider3DComponent& Collider, const FVector& Scale);

    /** True when Scale's axes differ in size by more than a hundredth */
    [[nodiscard]] static bool IsUneven(const FVector& Scale);

    /** Where the body of an entity at Placed goes, with Collider already scaled */
    [[nodiscard]] static b3WorldTransform GetBodyPlacement(
        const FDoubleVector& Origin, const FTransform& Placed, const TOptional<CCollider3DComponent>& Collider);

    /** The definition of the body of the entity numbered Number at Placed; a wheel may turn fast */
    [[nodiscard]] static b3BodyDef MakeBodyDef(const FDoubleVector& Origin, const FTransform& Placed, uint32 Number,
        const TOptional<CBody3DComponent>& Settings, const TOptional<CCollider3DComponent>& Collider, bool bWheel);

    /** The definition of a wheel's joint: it springs along the parent's up axis from where Own is placed */
    [[nodiscard]] static b3WheelJointDef MakeWheelJointDef(
        uint32 Number, b3BodyId Own, const FTransform& Placed, b3BodyId Parent, const FTransform& ParentPlaced);

    /** The physics' type of body for Settings and Collider */
    [[nodiscard]] static b3BodyType GetType(
        const TOptional<CBody3DComponent>& Settings, const TOptional<CCollider3DComponent>& Collider);

    /** True when a Mesh collider without art pieces collides on triangles */
    [[nodiscard]] static bool UsesTriangles(b3BodyType Type, bool bSensor) { return Type == b3_staticBody && !bSensor; }

    /** The shapes of the body Id */
    [[nodiscard]] static TArray<b3ShapeId> GetShapes(b3BodyId Id);

    /** Adds a ball to the body Id when Start equals End, else a capsule between them; in meters */
    static void AddRoundShape(b3BodyId Id, const b3ShapeDef& Shape, b3Vec3 Start, b3Vec3 End, float Radius);

    /** The joints on the body Id */
    [[nodiscard]] static TArray<b3JointId> GetJoints(b3BodyId Id);

    /** Wakes the bodies in the box around the body Id, unless it is a sensor, and those that a joint holds on it */
    static void WakeAround(b3BodyId Id);

    /** The user data that names the entity with the number Number */
    [[nodiscard]] static void* ToUserData(uint32 Number);

    /** The number of the entity that user data UserData names */
    [[nodiscard]] static uint32 FromUserData(void* UserData);

    /** True when Shape stops what moves */
    [[nodiscard]] static bool Stops(b3ShapeId Shape, uint64 IgnoredBody);

    /** The first shape in World that stops Proxy, or a ray when null */
    [[nodiscard]] static FCast Cast(b3WorldId World, const FDoubleVector& Origin, const FVector& From, const FVector& Path,
        const b3ShapeProxy* Proxy, const b3QueryFilter& Filter, uint64 IgnoredBody);

    /** Keeps the closest hit of a ray or shape cast that is not a sensor or ignored body */
    static float OnCastHit(b3ShapeId Shape, b3Pos Point, b3Vec3 Normal, float Fraction, uint64_t Material, int Triangle,
        int Child, void* Context);

    /** The filter of a cast or an overlap that meets the shapes on Layers, a mask of layer bits */
    [[nodiscard]] static b3QueryFilter GetQueryFilter(uint64 Layers);

    /** Adds each overlapped non-sensor shape to the stored shape ids that Context points to */
    static bool OnOverlap(b3ShapeId Shape, void* Context);

    /** Sets on the body Id each setting that differs between Old and New */
    static void SetChangedSettings(
        b3BodyId Id, const TOptional<CBody3DComponent>& Old, const TOptional<CBody3DComponent>& New);

    /** Gives the wheel joint Joint every setting of Wheel; where the wheel was placed stays its zero */
    static void SetWheel(b3JointId Joint, const CWheel3DComponent& Wheel);

    /** Gives the hinge Joint the motor and the limits of Hinge; where it was placed stays its zero */
    static void SetHinge(b3JointId Joint, const CJoint3DComponent& Hinge);

    /** The share of density the body Id's shapes keep so inertia fits Box3D; 1 when it fits */
    [[nodiscard]] static double GetInertiaDensityScale(b3BodyId Id);

    /** The convex hull around Points, in centimeters; null when the points are flat */
    [[nodiscard]] static b3HullData* MakeHull(TArrayView<const FVector> Points);

    /** The triangles of Mesh's body, or of its part Part */
    [[nodiscard]] static b3MeshData* MakeTriangles(const FMeshData& Mesh, int32 Part);

    /** The height field of Map, sized and ranged as Collider says, its holes included */
    [[nodiscard]] static b3HeightFieldData* MakeHeightField(
        const FGrayImage& Map, const CCollider3DComponent& Collider);

    /** Where the shapes of Event touch, and the normal from A to B */
    static void GetTouchPlace(const b3ContactBeginTouchEvent& Event, b3Pos& OutPoint, b3Vec3& OutNormal);
};

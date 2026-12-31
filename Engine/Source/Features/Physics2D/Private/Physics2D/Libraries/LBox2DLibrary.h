#pragma once

#include "Core/CoreMinimal.h"
#include "Physics2D/Components/CBody2DComponent.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "World/Types/FScenePlane.h"

#include <box2d/box2d.h>

// Converts between the engine's measures and the physics': units, angles, transforms, plane
class LBox2DLibrary final
{
public: // Functions
    LBox2DLibrary() = delete;

    /** A length in centimeters, in meters */
    [[nodiscard]] static float ToMeters(float Centimeters);

    /** A 2D vector in centimeters, in meters */
    [[nodiscard]] static b2Vec2 ToMeters(FVector2 Value);

    /** A length in meters, in centimeters */
    [[nodiscard]] static float FromMeters(float Meters);

    /** A 2D vector in meters, in centimeters */
    [[nodiscard]] static FVector2 FromMeters(b2Vec2 Value);

    /** The same 2D direction, without changing its length */
    [[nodiscard]] static FVector2 FromDirection(b2Vec2 Direction) { return FVector2(Direction.x, Direction.y); }

    /** Where the world transform Placed puts a body on Plane, in meters */
    [[nodiscard]] static b2Vec2 GetPosition(const FScenePlane& Plane, const FTransform& Placed);

    /** Which way the world transform Placed turns a body on Plane */
    [[nodiscard]] static b2Rot GetRotation(const FScenePlane& Plane, const FTransform& Placed);

    /** The physics' type of body for Settings; static without them */
    [[nodiscard]] static b2BodyType GetType(const TOptional<CBody2DComponent>& Settings);

    /** The body definition of an entity numbered Number at Placed on Plane */
    [[nodiscard]] static b2BodyDef MakeBodyDef(
        const FScenePlane& Plane, const FTransform& Placed, const TOptional<CBody2DComponent>& Settings, uint32 Number);

    /** Adds Collider's shape to the body Body; a polygon that bends inward, or has many corners, in parts */
    static void AddShape(b2BodyId Body, const CCollider2DComponent& Collider);

    /** Adds the sides of Piece to the body Body, with the friction and restitution of Outlines, and their stored ids to Shapes */
    static void AddOutline(b2BodyId Body, const struct COutlines2DComponent& Outlines, const struct FOutline2D& Piece, TArray<uint64>& Shapes);

    /** Lets what is one way in the physics world World stop only what comes from above */
    static void AllowOneWay(b2WorldId World);

    /** True when a shape that is one way stops something that it pushes to Normal, on the plane, and that is Depth centimeters in it */
    [[nodiscard]] static bool StopsOneWay(FVector2 Normal, float Depth);

    /** True when Shape stops only what comes from above */
    [[nodiscard]] static bool IsOneWay(b2ShapeId Shape);

    /** True when Shape is a part of a polygon, and its side at Point that faces Normal lies on another part: nothing is met there */
    [[nodiscard]] static bool IsInnerSide(b2ShapeId Shape, b2Pos Point, b2Vec2 Normal);

    /** How far the farthest point of Collider's shape is from its entity at most, in centimeters */
    [[nodiscard]] static float GetReach(const CCollider2DComponent& Collider);

    /** Wakes the bodies in the box around the body Body */
    static void WakeAround(b2BodyId Body);

    /** Wakes the bodies around Piece, a piece of the outline of the body Body */
    static void WakeAround(b2BodyId Body, const struct FOutline2D& Piece);

    /** The contact of A and B that Event began */
    [[nodiscard]] static FContact2D MakeContact(FEntity A, FEntity B, const b2ContactBeginTouchEvent& Event);

    /** The contact of a body Visitor that went into the sensor Sensor, at the body's center */
    [[nodiscard]] static FContact2D MakeSensorContact(
        FEntity Sensor, FEntity Visitor, const b2SensorBeginTouchEvent& Event);

    /** The entity of World whose body the shape Shape belongs to, or an invalid handle */
    [[nodiscard]] static FEntity FindEntity(class MWorld& World, b2ShapeId Shape);

    /** The filter of a query that leaves out sensors */
    [[nodiscard]] static b2QueryFilter GetSolidFilter();

    /** The filter of a query for what stops from all sides, or for what is one way */
    [[nodiscard]] static b2QueryFilter GetSolidFilter(bool bOneWay);

    /** True when Shape stops what moves, and is not of the body IgnoredBody, a stored id */
    [[nodiscard]] static bool Stops(b2ShapeId Shape, uint64 IgnoredBody);

    /** The number of the entity that user data UserData names */
    [[nodiscard]] static uint32 FromUserData(void* UserData);

private: // Functions
    /** True when A or B is one way and lets the other through. Normal points from A to B, and one is Depth centimeters in the other */
    [[nodiscard]] static bool LetsThrough(b2ShapeId A, b2ShapeId B, FVector2 Normal, float Depth);

    /** Wakes the bodies of World that touch the box Box */
    static void Wake(b2WorldId World, b2AABB Box);

    /** Adds the polygon of Points, in centimeters, to the body Body */
    static void AddPolygon(b2BodyId Body, const b2ShapeDef& Shape, TArrayView<const FVector2> Points);

    /** The user data that names the entity with the number Number */
    [[nodiscard]] static void* ToUserData(uint32 Number);
};

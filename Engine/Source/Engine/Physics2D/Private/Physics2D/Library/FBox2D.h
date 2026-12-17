#pragma once

#include "CoreMinimal.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "World/FScenePlane.h"

#include <box2d/box2d.h>

// Between the engine's measures and the physics': centimeters and meters, degrees and
// radians, the world's transforms and the 2D plane
class FBox2D final
{
public: // Functions
    FBox2D() = delete;

    /** A length in centimeters, in meters */
    [[nodiscard]] static float ToMeters(float Centimeters);

    /** A 2D vector in centimeters, in meters */
    [[nodiscard]] static b2Vec2 ToMeters(FVector2 Value);

    /** A 2D vector in meters, in centimeters */
    [[nodiscard]] static FVector2 FromMeters(b2Vec2 Value);

    /** The same 2D direction, without changing its length */
    [[nodiscard]] static FVector2 FromDirection(b2Vec2 Direction) { return FVector2(Direction.x, Direction.y); }

    /** Where the world transform Placed puts a body on Plane, in meters */
    [[nodiscard]] static b2Vec2 GetPosition(const FScenePlane& Plane, const FTransform& Placed);

    /** Which way the world transform Placed turns a body on Plane */
    [[nodiscard]] static b2Rot GetRotation(const FScenePlane& Plane, const FTransform& Placed);

    /** The physics' type of body for Settings; static without them */
    [[nodiscard]] static b2BodyType GetType(const TOptional<FBody2DComponent>& Settings);

    /** The body definition of an entity numbered Number at Placed on Plane, with Settings when it has a Body 2D */
    [[nodiscard]] static b2BodyDef MakeBodyDef(
        const FScenePlane& Plane, const FTransform& Placed, const TOptional<FBody2DComponent>& Settings, uint32 Number);

    /** Adds Collider's shape to the body Body, and returns it as a stored id */
    [[nodiscard]] static uint64 AddShape(b2BodyId Body, const FCollider2DComponent& Collider);

    /** The contact of A and B that Event began: the first point where they touch, or between them when there is none */
    [[nodiscard]] static FContact2D MakeContact(MEntity A, MEntity B, const b2ContactBeginTouchEvent& Event);

    /** The contact of a body Visitor that went into the sensor Sensor, at the body's center */
    [[nodiscard]] static FContact2D MakeSensorContact(
        MEntity Sensor, MEntity Visitor, const b2SensorBeginTouchEvent& Event);

    /** The entity of World whose body the shape Shape belongs to, or an invalid handle */
    [[nodiscard]] static MEntity FindEntity(class MWorld& World, b2ShapeId Shape);

private:
    /** The user data that names the entity with the number Number */
    [[nodiscard]] static void* ToUserData(uint32 Number);

    /** The number of the entity that user data UserData names */
    [[nodiscard]] static uint32 FromUserData(void* UserData);
};

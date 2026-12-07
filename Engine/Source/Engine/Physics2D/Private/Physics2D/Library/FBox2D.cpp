#include "Physics2D/Library/FBox2D.h"

#include "Physics2D/MPhysics2D.h"
#include "World/MWorld.h"

/** Centimeters in a meter: the engine measures in centimeters, the physics in meters */
static constexpr float CentimetersPerMeter = 100.0f;

float FBox2D::ToMeters(float Centimeters)
{
    return Centimeters / CentimetersPerMeter;
}

b2Vec2 FBox2D::ToMeters(FVector2 Value)
{
    return {ToMeters(Value.X), ToMeters(Value.Y)};
}

FVector2 FBox2D::FromMeters(b2Vec2 Value)
{
    return FromDirection(Value) * CentimetersPerMeter;
}

b2Vec2 FBox2D::GetPosition(const FScenePlane& Plane, const FTransform& Placed)
{
    return ToMeters(Plane.ToPlane(Placed.Location));
}

b2Rot FBox2D::GetRotation(const FScenePlane& Plane, const FTransform& Placed)
{
    return b2MakeRot(Plane.ToPlaneAngle(Placed.Rotation));
}

b2BodyType FBox2D::GetType(const TOptional<FBody2DComponent>& Settings)
{
    if (!Settings.IsSet())
    {
        return b2_staticBody;
    }
    switch (Settings->Type)
    {
    case EBody2DType::Static:    return b2_staticBody;
    case EBody2DType::Kinematic: return b2_kinematicBody;
    case EBody2DType::Dynamic:   return b2_dynamicBody;
    }
    return b2_staticBody;
}

b2BodyDef FBox2D::MakeBodyDef(
    const FScenePlane& Plane, const FTransform& Placed, const TOptional<FBody2DComponent>& Settings, uint32 Number)
{
    b2BodyDef Definition = b2DefaultBodyDef();
    Definition.type = GetType(Settings);
    Definition.position = GetPosition(Plane, Placed);
    Definition.rotation = GetRotation(Plane, Placed);
    Definition.userData = ToUserData(Number);
    if (Settings.IsSet())
    {
        Definition.linearVelocity = ToMeters(Settings->Velocity);
        Definition.angularVelocity = FMath::DegreesToRadians(Settings->AngularVelocity);
        Definition.linearDamping = Settings->LinearDamping;
        Definition.angularDamping = Settings->AngularDamping;
        Definition.gravityScale = Settings->GravityScale;
        Definition.isBullet = Settings->bBullet;
        Definition.motionLocks.angularZ = Settings->bFixedRotation;
    }
    return Definition;
}

uint64 FBox2D::AddShape(b2BodyId Body, const FCollider2DComponent& Collider)
{
    // Every shape reports what it touches, and is noticed by sensors
    b2ShapeDef Shape = b2DefaultShapeDef();
    Shape.density = Collider.Density;
    Shape.material.friction = Collider.Friction;
    Shape.material.restitution = Collider.Restitution;
    Shape.isSensor = Collider.bSensor;
    Shape.enableSensorEvents = true;
    Shape.enableContactEvents = !Collider.bSensor;
    if (Collider.Shape == ECollider2DShape::Circle)
    {
        const b2Circle Circle{.center = ToMeters(Collider.Offset), .radius = ToMeters(Collider.Radius)};
        return b2StoreShapeId(b2CreateCircleShape(Body, &Shape, &Circle));
    }
    const FVector2 HalfSize = Collider.Size * ToMeters(0.5f);
    const b2Polygon Box = b2MakeOffsetBox(HalfSize.X, HalfSize.Y, ToMeters(Collider.Offset), b2Rot_identity);
    return b2StoreShapeId(b2CreatePolygonShape(Body, &Shape, &Box));
}

FContact2D FBox2D::MakeContact(MEntity A, MEntity B, const b2ContactBeginTouchEvent& Event)
{
    const b2BodyId BodyA = b2Shape_GetBody(Event.shapeIdA);
    const b2Vec2 CenterA = b2Body_GetPosition(BodyA);
    const b2Vec2 CenterB = b2Body_GetPosition(b2Shape_GetBody(Event.shapeIdB));
    b2Vec2 Point{(CenterA.x + CenterB.x) * 0.5f, (CenterA.y + CenterB.y) * 0.5f};
    b2Vec2 Normal = b2Normalize(b2Sub(CenterB, CenterA));
    if (b2Contact_IsValid(Event.contactId))
    {
        const b2ContactData Data = b2Contact_GetData(Event.contactId);
        if (Data.manifold.pointCount > 0)
        {
            Point = b2OffsetPos(b2Body_GetWorldCenter(BodyA), Data.manifold.points[0].anchorA);
            Normal = Data.manifold.normal;
        }
    }
    return {.A = A, .B = B, .Point = FromMeters(Point), .Normal = FromDirection(Normal)};
}

FContact2D FBox2D::MakeSensorContact(MEntity Sensor, MEntity Visitor, const b2SensorBeginTouchEvent& Event)
{
    const b2Vec2 SensorCenter = b2Body_GetPosition(b2Shape_GetBody(Event.sensorShapeId));
    const b2Vec2 VisitorCenter = b2Body_GetPosition(b2Shape_GetBody(Event.visitorShapeId));
    const b2Vec2 Normal = b2Normalize(b2Sub(VisitorCenter, SensorCenter));
    return {.A = Sensor, .B = Visitor, .Point = FromMeters(VisitorCenter), .Normal = FromDirection(Normal)};
}

MEntity FBox2D::FindEntity(MWorld& World, b2ShapeId Shape)
{
    if (!b2Shape_IsValid(Shape))
    {
        return MEntity();
    }
    return World.GetEntity(FromUserData(b2Body_GetUserData(b2Shape_GetBody(Shape))));
}

void* FBox2D::ToUserData(uint32 Number)
{
    return reinterpret_cast<void*>(static_cast<uintptr_t>(Number));
}

uint32 FBox2D::FromUserData(void* UserData)
{
    return static_cast<uint32>(reinterpret_cast<uintptr_t>(UserData));
}

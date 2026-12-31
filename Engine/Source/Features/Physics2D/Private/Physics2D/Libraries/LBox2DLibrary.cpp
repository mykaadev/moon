#include "Physics2D/Libraries/LBox2DLibrary.h"

#include "Core/Math/Libraries/LPolygonsLibrary.h"
#include "Physics2D/Components/CBody2DComponent.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "Physics2D/Components/COutlines2DComponent.h"
#include "Physics2D/Subsystems/SPhysics2DSubsystem.h"
#include "World/Objects/MWorld.h"

/** Centimeters in a meter: the engine measures in centimeters, the physics in meters */
static constexpr float CentimetersPerMeter = 100.0f;

/** The category of the shapes that are sensors, so that a query can leave them out */
static constexpr uint64 SensorCategory = 2;

/** The category of the shapes that stop only what comes from above */
static constexpr uint64 OneWayCategory = 4;

/** How steep a side that is one way may be and still stop: the least that it faces up */
static constexpr float OneWayUp = 0.5f;

/** How deep something may be in what is one way and still count as on it, in centimeters: what a step takes a runner into a ramp */
static constexpr float OneWayDepth = 10.0f;

/** How much larger than an outline the shape around it may be before it counts as bent inward, as a part of the outline */
static constexpr float HullSlack = 0.001f;

/** The longest side of an outline that is left out, in centimeters */
static constexpr float ShortestSide = 1.0f;

float LBox2DLibrary::ToMeters(float Centimeters)
{
    return Centimeters / CentimetersPerMeter;
}

b2Vec2 LBox2DLibrary::ToMeters(FVector2 Value)
{
    return b2Vec2(ToMeters(Value.X), ToMeters(Value.Y));
}

float LBox2DLibrary::FromMeters(float Meters)
{
    return Meters * CentimetersPerMeter;
}

FVector2 LBox2DLibrary::FromMeters(b2Vec2 Value)
{
    return FromDirection(Value) * CentimetersPerMeter;
}

b2Vec2 LBox2DLibrary::GetPosition(const FScenePlane& Plane, const FTransform& Placed)
{
    return ToMeters(Plane.ToPlane(Placed.Location));
}

b2Rot LBox2DLibrary::GetRotation(const FScenePlane& Plane, const FTransform& Placed)
{
    return b2MakeRot(Plane.ToPlaneAngle(Placed.Rotation));
}

b2BodyType LBox2DLibrary::GetType(const TOptional<CBody2DComponent>& Settings)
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

b2BodyDef LBox2DLibrary::MakeBodyDef(
    const FScenePlane& Plane, const FTransform& Placed, const TOptional<CBody2DComponent>& Settings, uint32 Number)
{
    b2BodyDef Definition = b2DefaultBodyDef();
    Definition.type = GetType(Settings);
    Definition.position = GetPosition(Plane, Placed);
    Definition.rotation = GetRotation(Plane, Placed);
    Definition.userData = ToUserData(Number);
    if (Settings.IsSet())
    {
        Definition.linearVelocity = ToMeters(Settings->Velocity);
        Definition.angularVelocity = LMathLibrary::DegreesToRadians(Settings->AngularVelocity);
        Definition.linearDamping = Settings->LinearDamping;
        Definition.angularDamping = Settings->AngularDamping;
        Definition.gravityScale = Settings->GravityScale;
        Definition.isBullet = Settings->bBullet;
        Definition.motionLocks.angularZ = Settings->bFixedRotation;
    }
    return Definition;
}

void LBox2DLibrary::AddShape(b2BodyId Body, const CCollider2DComponent& Collider)
{
    // Every shape reports what it touches, and is noticed by sensors
    b2ShapeDef Shape = b2DefaultShapeDef();
    Shape.density = Collider.Density;
    Shape.material.friction = Collider.Friction;
    Shape.material.restitution = Collider.Restitution;
    Shape.isSensor = Collider.bSensor;
    Shape.filter.categoryBits = Collider.bSensor ? SensorCategory : Collider.bOneWay ? OneWayCategory : Shape.filter.categoryBits;
    Shape.enablePreSolveEvents = Collider.bOneWay;
    Shape.enableSensorEvents = true;
    Shape.enableContactEvents = !Collider.bSensor;
    if (Collider.GetHalfLine() > 0.0f)
    {
        b2Capsule Capsule;
        Capsule.center1 = ToMeters(Collider.Offset - FVector2(0.0f, Collider.GetHalfLine()));
        Capsule.center2 = ToMeters(Collider.Offset + FVector2(0.0f, Collider.GetHalfLine()));
        Capsule.radius = ToMeters(Collider.Radius);
        b2CreateCapsuleShape(Body, &Shape, &Capsule);
        return;
    }
    if (Collider.Shape == ECollider2DShape::Polygon)
    {
        AddPolygon(Body, Shape, Collider.Points);
        return;
    }
    if (Collider.Shape != ECollider2DShape::Box)
    {
        b2Circle Circle;
        Circle.center = ToMeters(Collider.Offset);
        Circle.radius = ToMeters(Collider.Radius);
        b2CreateCircleShape(Body, &Shape, &Circle);
        return;
    }
    const FVector2 HalfSize = Collider.Size * ToMeters(0.5f);
    const b2Polygon Box = b2MakeOffsetBox(HalfSize.X, HalfSize.Y, ToMeters(Collider.Offset), b2Rot_identity);
    b2CreatePolygonShape(Body, &Shape, &Box);
}

void LBox2DLibrary::AddOutline(b2BodyId Body, const COutlines2DComponent& Outlines, const FOutline2D& Piece, TArray<uint64>& Shapes)
{
    // Sensors do not notice ground, which is everywhere
    b2ShapeDef Shape = b2DefaultShapeDef();
    Shape.material.friction = Outlines.Friction;
    Shape.material.restitution = Outlines.Restitution;
    Shape.enableContactEvents = true;
    Shape.updateBodyMass = false;
    const uint64 Category = Shape.filter.categoryBits;
    for (const FOutlineSide2D& Side : Piece.Sides)
    {
        // The physics takes no side that is almost a point
        b2ChainSegment Segment;
        Segment.ghost1 = ToMeters(Side.Before);
        Segment.segment.point1 = ToMeters(Side.From);
        Segment.segment.point2 = ToMeters(Side.To);
        Segment.ghost2 = ToMeters(Side.After);
        Segment.chainId = 0;
        if (b2Distance(Segment.segment.point1, Segment.segment.point2) <= ToMeters(ShortestSide))
        {
            continue;
        }
        Shape.filter.categoryBits = Side.bOneWay ? OneWayCategory : Category;
        Shape.enablePreSolveEvents = Side.bOneWay;
        Shapes.Add(b2StoreShapeId(b2CreateChainSegmentShape(Body, &Shape, &Segment)));
    }
}

void LBox2DLibrary::AddPolygon(b2BodyId Body, const b2ShapeDef& Shape, TArrayView<const FVector2> Points)
{
    // One part is steadier and cheaper than several, so the triangles are only for what the physics cannot take whole
    const auto MakeHull = [](TArrayView<const FVector2> Corners)
    {
        b2Vec2 Hull[B2_MAX_POLYGON_VERTICES];
        for (int32 Index = 0; Index < Corners.Num(); ++Index)
        {
            Hull[Index] = ToMeters(Corners[Index]);
        }
        return b2ComputeHull(Hull, Corners.Num());
    };
    const auto Add = [Body, &Shape](const b2Hull& Hull)
    {
        const b2Polygon Part = b2MakePolygon(&Hull, 0.0f);
        b2CreatePolygonShape(Body, &Shape, &Part);
    };
    if (Points.Num() >= 3 && Points.Num() <= B2_MAX_POLYGON_VERTICES)
    {
        const b2Hull Whole = MakeHull(Points);
        TArray<FVector2> Around;
        for (int32 Index = 0; Index < Whole.count; ++Index)
        {
            Around.Add(FromMeters(Whole.points[Index]));
        }
        if (LPolygonsLibrary::GetArea(Around) <= LMathLibrary::Abs(LPolygonsLibrary::GetArea(Points)) * (1.0f + HullSlack))
        {
            if (Whole.count > 0)
            {
                Add(Whole);
            }
            return;
        }
    }
    const TArray<uint32> Triangles = LPolygonsLibrary::Fill(Points);
    for (int32 First = 0; First + 2 < Triangles.Num(); First += 3)
    {
        // A triangle too thin for the physics is nothing to stand on either
        const FVector2 Corners[] = {Points[Triangles[First]], Points[Triangles[First + 1]], Points[Triangles[First + 2]]};
        if (const b2Hull Part = MakeHull(Corners); Part.count > 0)
        {
            Add(Part);
        }
    }
}

void LBox2DLibrary::AllowOneWay(b2WorldId World)
{
    b2World_SetPreSolveCallback(World,
        [](b2ShapeId A, b2ShapeId B, b2Manifold* Touch, void*)
        {
            float Depth = 0.0f;
            for (int32 Index = 0; Index < Touch->pointCount; ++Index)
            {
                Depth = LMathLibrary::Max(Depth, -FromMeters(Touch->points[Index].separation));
            }
            Touch->pointCount = LetsThrough(A, B, FromDirection(Touch->normal), Depth) ? 0 : Touch->pointCount;
        },
        [](b2ShapeId A, b2ShapeId B, b2Pos, b2Vec2 Normal, void*)
        {
            return !LetsThrough(A, B, FromDirection(Normal), 0.0f);
        }, nullptr);
}

bool LBox2DLibrary::LetsThrough(b2ShapeId A, b2ShapeId B, FVector2 Normal, float Depth)
{
    return (IsOneWay(A) && !StopsOneWay(Normal, Depth)) || (IsOneWay(B) && !StopsOneWay(-Normal, Depth));
}

bool LBox2DLibrary::StopsOneWay(FVector2 Normal, float Depth)
{
    return Normal.Y >= OneWayUp && Depth <= OneWayDepth;
}

bool LBox2DLibrary::IsOneWay(b2ShapeId Shape)
{
    return b2Shape_GetFilter(Shape).categoryBits == OneWayCategory;
}

bool LBox2DLibrary::IsInnerSide(b2ShapeId Shape, b2Pos Point, b2Vec2 Normal)
{
    // An outline has only outer sides
    if (b2Shape_GetType(Shape) == b2_chainSegmentShape)
    {
        return false;
    }
    const b2BodyId Body = b2Shape_GetBody(Shape);
    const int32 Count = b2Body_GetShapeCount(Body);
    if (Count < 2)
    {
        return false;
    }
    TArray<b2ShapeId> Parts;
    Parts.SetNum(Count);
    b2Body_GetShapes(Body, Parts.GetData(), Count);

    // A little before the side, where the ground is free in front of an outer one
    const b2Pos Before = b2OffsetPos(Point, b2MulSV(ToMeters(0.1f), Normal));
    return Parts.ContainsByPredicate([Before](b2ShapeId Part) { return b2Shape_TestPoint(Part, Before); });
}

float LBox2DLibrary::GetReach(const CCollider2DComponent& Collider)
{
    if (Collider.Shape == ECollider2DShape::Polygon)
    {
        float Farthest = 0.0f;
        for (const FVector2 Point : Collider.Points)
        {
            Farthest = LMathLibrary::Max(Farthest, Point.Length());
        }
        return Farthest;
    }
    return (Collider.Shape == ECollider2DShape::Box ? Collider.Size.Length() * 0.5f : Collider.Radius + Collider.GetHalfLine()) + Collider.Offset.Length();
}

void LBox2DLibrary::WakeAround(b2BodyId Body)
{
    Wake(b2Body_GetWorld(Body), b2Body_ComputeBounds(Body));
}

void LBox2DLibrary::WakeAround(b2BodyId Body, const FOutline2D& Piece)
{
    // The body may be turned, so the box around the turned one
    b2AABB Box;
    Box.lowerBound = b2Body_GetWorldPoint(Body, ToMeters(Piece.Min));
    Box.upperBound = Box.lowerBound;
    for (const FVector2 Corner : {Piece.Max, FVector2(Piece.Min.X, Piece.Max.Y), FVector2(Piece.Max.X, Piece.Min.Y)})
    {
        const b2Vec2 Place = b2Body_GetWorldPoint(Body, ToMeters(Corner));
        Box.lowerBound = b2Min(Box.lowerBound, Place);
        Box.upperBound = b2Max(Box.upperBound, Place);
    }

    // What rests on it is a little beside it
    const float Beside = ToMeters(5.0f);
    Box.lowerBound = b2Sub(Box.lowerBound, b2Vec2(Beside, Beside));
    Box.upperBound = b2Add(Box.upperBound, b2Vec2(Beside, Beside));
    Wake(b2Body_GetWorld(Body), Box);
}

void LBox2DLibrary::Wake(b2WorldId World, b2AABB Box)
{
    const auto WakeOne = [](b2ShapeId Shape, void*)
    {
        b2Body_SetAwake(b2Shape_GetBody(Shape), true);
        return true;
    };
    b2World_OverlapAABB(World, b2Pos_zero, Box, b2DefaultQueryFilter(), WakeOne, nullptr);
}

FContact2D LBox2DLibrary::MakeContact(FEntity A, FEntity B, const b2ContactBeginTouchEvent& Event)
{
    const b2BodyId BodyA = b2Shape_GetBody(Event.shapeIdA);
    const b2Vec2 CenterA = b2Body_GetPosition(BodyA);
    const b2Vec2 CenterB = b2Body_GetPosition(b2Shape_GetBody(Event.shapeIdB));
    b2Vec2 Point = b2Vec2((CenterA.x + CenterB.x) * 0.5f, (CenterA.y + CenterB.y) * 0.5f);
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
    return FContact2D(A, B, FromMeters(Point), FromDirection(Normal));
}

FContact2D LBox2DLibrary::MakeSensorContact(FEntity Sensor, FEntity Visitor, const b2SensorBeginTouchEvent& Event)
{
    const b2Vec2 SensorCenter = b2Body_GetPosition(b2Shape_GetBody(Event.sensorShapeId));
    const b2Vec2 VisitorCenter = b2Body_GetPosition(b2Shape_GetBody(Event.visitorShapeId));
    const b2Vec2 Normal = b2Normalize(b2Sub(VisitorCenter, SensorCenter));
    return FContact2D(Sensor, Visitor, FromMeters(VisitorCenter), FromDirection(Normal));
}

FEntity LBox2DLibrary::FindEntity(MWorld& World, b2ShapeId Shape)
{
    if (!b2Shape_IsValid(Shape))
    {
        return FEntity();
    }
    return World.GetEntity(FromUserData(b2Body_GetUserData(b2Shape_GetBody(Shape))));
}

b2QueryFilter LBox2DLibrary::GetSolidFilter()
{
    b2QueryFilter Filter = b2DefaultQueryFilter();
    Filter.maskBits = ~SensorCategory;
    return Filter;
}

b2QueryFilter LBox2DLibrary::GetSolidFilter(bool bOneWay)
{
    b2QueryFilter Filter = b2DefaultQueryFilter();
    Filter.maskBits = bOneWay ? OneWayCategory : ~(SensorCategory | OneWayCategory);
    return Filter;
}

bool LBox2DLibrary::Stops(b2ShapeId Shape, uint64 IgnoredBody)
{
    return !b2Shape_IsSensor(Shape) && b2StoreBodyId(b2Shape_GetBody(Shape)) != IgnoredBody;
}

void* LBox2DLibrary::ToUserData(uint32 Number)
{
    return reinterpret_cast<void*>(static_cast<uintptr_t>(Number));
}

uint32 LBox2DLibrary::FromUserData(void* UserData)
{
    return static_cast<uint32>(reinterpret_cast<uintptr_t>(UserData));
}

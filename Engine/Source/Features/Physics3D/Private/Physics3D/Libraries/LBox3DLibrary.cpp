#include "Physics3D/Libraries/LBox3DLibrary.h"

#include "Assets/Meshes/Libraries/LMeshesLibrary.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "Physics3D/Components/CJoint3DComponent.h"
#include "Physics3D/Components/CWheel3DComponent.h"

/** Centimeters in a meter: the engine measures in centimeters, the physics in meters */
static constexpr float CentimetersPerMeter = 100.0f;

/** Meters in a centimeter, in double precision for world positions */
static constexpr double MetersPerCentimeter = 1.0 / static_cast<double>(CentimetersPerMeter);

/** The most corners a convex hull keeps, within Box3D's limit of 255 half edges */
static constexpr int32 MaxHullCorners = 40;

/** The fewest corners a convex hull is tried with, when a hull of more corners has too many edges */
static constexpr int32 MinHullCorners = 8;

/** How close two corners of a mesh's triangles are joined, in meters */
static constexpr float WeldTolerance = 0.001f;

/** The largest inertia determinant, in (kg m²)³, that Box3D's single precision holds safely */
static constexpr double MaxInertiaDeterminant = 1.0e36;

float LBox3DLibrary::ToMeters(float Centimeters)
{
    return Centimeters / CentimetersPerMeter;
}

b3Vec3 LBox3DLibrary::ToMeters(const FVector& Value)
{
    return b3Vec3(ToMeters(Value.X), ToMeters(Value.Y), ToMeters(Value.Z));
}

float LBox3DLibrary::FromMeters(float Meters)
{
    return Meters * CentimetersPerMeter;
}

FVector LBox3DLibrary::FromMeters(b3Vec3 Value)
{
    return FromDirection(Value) * CentimetersPerMeter;
}

FDoubleVector LBox3DLibrary::ToWorldMeters(const FVector& Offset)
{
    const double Centimeters = CentimetersPerMeter;
    return FDoubleVector(static_cast<double>(Offset.X) / Centimeters, static_cast<double>(Offset.Y) / Centimeters,
        static_cast<double>(Offset.Z) / Centimeters);
}

b3Pos LBox3DLibrary::ToPosition(const FDoubleVector& Origin, const FVector& Location)
{
    const FDoubleVector Position = Origin + FDoubleVector::From(Location) * MetersPerCentimeter;
    return b3Pos(Position.X, Position.Y, Position.Z);
}

FVector LBox3DLibrary::FromPosition(const FDoubleVector& Origin, b3Pos Position)
{
    // The difference stays in double precision until it is small
    const FDoubleVector Offset = FDoubleVector(Position.x - Origin.X, Position.y - Origin.Y, Position.z - Origin.Z);
    return (Offset * static_cast<double>(CentimetersPerMeter)).ToVector();
}

b3Quat LBox3DLibrary::ToQuat(const FQuat& Rotation)
{
    return b3NormalizeQuat(b3Quat(b3Vec3(Rotation.X, Rotation.Y, Rotation.Z), Rotation.W));
}

FQuat LBox3DLibrary::FromQuat(b3Quat Rotation)
{
    return FQuat(Rotation.v.x, Rotation.v.y, Rotation.v.z, Rotation.s);
}

b3Quat LBox3DLibrary::GetFrameAlong(const FVector& Axis)
{
    return ToQuat(FQuat::FromTo(FVector::Up(), Axis.IsNearlyZero() ? FVector::Up() : Axis.GetSafeNormal()));
}

b3Vec3 LBox3DLibrary::ToRadians(const FVector& DegreesPerSecond)
{
    return b3Vec3(LMathLibrary::DegreesToRadians(DegreesPerSecond.X), LMathLibrary::DegreesToRadians(DegreesPerSecond.Y),
        LMathLibrary::DegreesToRadians(DegreesPerSecond.Z));
}

FVector LBox3DLibrary::FromRadians(b3Vec3 RadiansPerSecond)
{
    return FVector(LMathLibrary::RadiansToDegrees(RadiansPerSecond.x), LMathLibrary::RadiansToDegrees(RadiansPerSecond.y),
        LMathLibrary::RadiansToDegrees(RadiansPerSecond.z));
}

bool LBox3DLibrary::IsStretched(const CCollider3DComponent& Collider, const FVector& Scale)
{
    switch (Collider.Shape)
    {
    case ECollider3DShape::Sphere:      return IsUneven(Scale);
    case ECollider3DShape::Capsule:     return IsUneven(FVector(Scale.X, Scale.Y, Scale.X));
    case ECollider3DShape::Box:
    case ECollider3DShape::Mesh:
    case ECollider3DShape::HeightField: return false;
    }
    return false;
}

bool LBox3DLibrary::IsUneven(const FVector& Scale)
{
    const FVector Size = Scale.GetAbs();
    return Size.GetMax() > Size.GetMin() * 1.01f;
}

b3WorldTransform LBox3DLibrary::GetBodyPlacement(
    const FDoubleVector& Origin, const FTransform& Placed, const TOptional<CCollider3DComponent>& Collider)
{
    if (!Collider.IsSet() || Collider->Shape != ECollider3DShape::HeightField)
    {
        return b3WorldTransform(ToPosition(Origin, Placed.Location), ToQuat(Placed.Rotation));
    }

    // A quarter turn about X lays the field's up axis, y, along Z, and its rows, z, along -Y
    const FVector Corner = Collider->Offset + FVector(-Collider->Size.X * 0.5f, Collider->Size.Y * 0.5f, 0.0f);
    const FQuat Lay = FQuat::FromAxisAngle(FVector::Forward(), LMathLibrary::Pi * 0.5f);
    return b3WorldTransform(ToPosition(Origin, Placed.Location + Placed.Rotation.RotateVector(Corner)), ToQuat(Placed.Rotation * Lay));
}

b3BodyType LBox3DLibrary::GetType(const TOptional<CBody3DComponent>& Settings, const TOptional<CCollider3DComponent>& Collider)
{
    if (!Settings.IsSet() || (Collider.IsSet() && Collider->Shape == ECollider3DShape::HeightField))
    {
        return b3_staticBody;
    }
    switch (Settings->Type)
    {
    case EBody3DType::Static:    return b3_staticBody;
    case EBody3DType::Kinematic: return b3_kinematicBody;
    case EBody3DType::Dynamic:   return b3_dynamicBody;
    }
    return b3_staticBody;
}

TArray<b3ShapeId> LBox3DLibrary::GetShapes(b3BodyId Id)
{
    TArray<b3ShapeId> Shapes;
    Shapes.SetNum(b3Body_GetShapeCount(Id));
    b3Body_GetShapes(Id, Shapes.GetData(), Shapes.Num());
    return Shapes;
}

void LBox3DLibrary::AddRoundShape(b3BodyId Id, const b3ShapeDef& Shape, b3Vec3 Start, b3Vec3 End, float Radius)
{
    if (Start.x == End.x && Start.y == End.y && Start.z == End.z)
    {
        b3Sphere Sphere;
        Sphere.center = Start;
        Sphere.radius = Radius;
        b3CreateSphereShape(Id, &Shape, &Sphere);
        return;
    }
    b3Capsule Capsule;
    Capsule.center1 = Start;
    Capsule.center2 = End;
    Capsule.radius = Radius;
    b3CreateCapsuleShape(Id, &Shape, &Capsule);
}

TArray<b3JointId> LBox3DLibrary::GetJoints(b3BodyId Id)
{
    TArray<b3JointId> Joints;
    Joints.SetNum(b3Body_GetJointCount(Id));
    b3Body_GetJoints(Id, Joints.GetData(), Joints.Num());
    return Joints;
}

void LBox3DLibrary::WakeAround(b3BodyId Id)
{
    // Box3D looks for no touch between a static body and one that sleeps. On the static ones found, waking does nothing
    if (const TArray<b3ShapeId> Own = GetShapes(Id); !Own.IsEmpty() && !b3Shape_IsSensor(Own[0]))
    {
        TArray<uint64> Shapes;
        b3World_OverlapAABB(b3Body_GetWorld(Id), b3Body_ComputeAABB(Id), b3DefaultQueryFilter(), &OnOverlap, &Shapes);
        for (const uint64 Shape : Shapes)
        {
            b3Body_SetAwake(b3Shape_GetBody(b3LoadShapeId(Shape)), true);
        }
    }
    for (const b3JointId Joint : GetJoints(Id))
    {
        b3Joint_WakeBodies(Joint);
    }
}

b3BodyDef LBox3DLibrary::MakeBodyDef(const FDoubleVector& Origin, const FTransform& Placed, uint32 Number,
    const TOptional<CBody3DComponent>& Settings, const TOptional<CCollider3DComponent>& Collider, bool bWheel)
{
    b3BodyDef Definition = b3DefaultBodyDef();
    const b3WorldTransform Where = GetBodyPlacement(Origin, Placed, Collider);
    Definition.type = GetType(Settings, Collider);
    Definition.position = Where.p;
    Definition.rotation = Where.q;
    Definition.userData = ToUserData(Number);
    Definition.allowFastRotation = bWheel;
    if (Settings.IsSet())
    {
        Definition.linearVelocity = ToMeters(Settings->Velocity);
        Definition.angularVelocity = ToRadians(Settings->AngularVelocity);
        Definition.linearDamping = Settings->LinearDamping;
        Definition.angularDamping = Settings->AngularDamping;
        Definition.gravityScale = Settings->GravityScale;
        Definition.isBullet = Settings->bBullet;
        Definition.motionLocks.angularX = Settings->bFixedRotation;
        Definition.motionLocks.angularY = Settings->bFixedRotation;
        Definition.motionLocks.angularZ = Settings->bFixedRotation;
    }
    return Definition;
}

b3WheelJointDef LBox3DLibrary::MakeWheelJointDef(
    uint32 Number, b3BodyId Own, const FTransform& Placed, b3BodyId Parent, const FTransform& ParentPlaced)
{
    // The frame on the parent springs along x and turns about z
    b3Matrix3 Axes;
    Axes.cx = b3Vec3(0.0f, 0.0f, 1.0f);
    Axes.cy = b3Vec3(1.0f, 0.0f, 0.0f);
    Axes.cz = b3Vec3(0.0f, 1.0f, 0.0f);
    const b3Quat FrameOnParent = b3MakeQuatFromMatrix(&Axes);
    const FVector OnParent = ParentPlaced.Rotation.Inverse().RotateVector(Placed.Location - ParentPlaced.Location);
    b3WheelJointDef Definition = b3DefaultWheelJointDef();
    Definition.base.userData = ToUserData(Number);
    Definition.base.bodyIdA = Parent;
    Definition.base.bodyIdB = Own;
    Definition.base.localFrameA.p = ToMeters(OnParent);
    Definition.base.localFrameA.q = FrameOnParent;
    Definition.base.localFrameB.p = b3Vec3(0.0f, 0.0f, 0.0f);
    Definition.base.localFrameB.q =
        b3InvMulQuat(ToQuat(Placed.Rotation), b3MulQuat(ToQuat(ParentPlaced.Rotation), FrameOnParent));
    Definition.enableSuspensionLimit = true;
    Definition.enableSteeringLimit = true;
    return Definition;
}

void* LBox3DLibrary::ToUserData(uint32 Number)
{
    return reinterpret_cast<void*>(static_cast<uintptr_t>(Number));
}

uint32 LBox3DLibrary::FromUserData(void* UserData)
{
    return static_cast<uint32>(reinterpret_cast<uintptr_t>(UserData));
}

bool LBox3DLibrary::Stops(b3ShapeId Shape, uint64 IgnoredBody)
{
    return !b3Shape_IsSensor(Shape) && b3StoreBodyId(b3Shape_GetBody(Shape)) != IgnoredBody;
}

LBox3DLibrary::FCast LBox3DLibrary::Cast(b3WorldId World, const FDoubleVector& Origin, const FVector& From, const FVector& Path,
    const b3ShapeProxy* Proxy, const b3QueryFilter& Filter, uint64 IgnoredBody)
{
    FCast Cast;
    Cast.IgnoredBody = IgnoredBody;
    const b3Pos Start = ToPosition(Origin, From);
    if (Proxy == nullptr)
    {
        b3World_CastRay(World, Start, ToMeters(Path), Filter, &OnCastHit, &Cast);
    }
    else
    {
        b3World_CastShape(World, Start, Proxy, ToMeters(Path), Filter, &OnCastHit, &Cast);
    }
    return Cast;
}

float LBox3DLibrary::OnCastHit(b3ShapeId Shape, b3Pos Point, b3Vec3 Normal, float Fraction, uint64_t, int, int, void* Context)
{
    FCast& Cast = *static_cast<FCast*>(Context);
    if (!Stops(Shape, Cast.IgnoredBody))
    {
        return -1.0f;
    }

    // Shapes come in any order: the cast keeps the closest, and clips the ray there
    if (!Cast.bHit || Fraction < Cast.Fraction)
    {
        Cast.bHit = true;
        Cast.Shape = Shape;
        Cast.Point = Point;
        Cast.Normal = Normal;
        Cast.Fraction = Fraction;
    }
    return Cast.Fraction;
}

b3QueryFilter LBox3DLibrary::GetQueryFilter(uint64 Layers)
{
    b3QueryFilter Filter = b3DefaultQueryFilter();
    Filter.maskBits = Layers;
    return Filter;
}

bool LBox3DLibrary::OnOverlap(b3ShapeId Shape, void* Context)
{
    if (!b3Shape_IsSensor(Shape))
    {
        static_cast<TArray<uint64>*>(Context)->Add(b3StoreShapeId(Shape));
    }
    return true;
}

void LBox3DLibrary::SetChangedSettings(
    b3BodyId Id, const TOptional<CBody3DComponent>& Old, const TOptional<CBody3DComponent>& New)
{
    const CBody3DComponent Was = Old.Get(CBody3DComponent());
    const CBody3DComponent Now = New.Get(CBody3DComponent());
    if (Now.LinearDamping != Was.LinearDamping)
    {
        b3Body_SetLinearDamping(Id, Now.LinearDamping);
    }
    if (Now.AngularDamping != Was.AngularDamping)
    {
        b3Body_SetAngularDamping(Id, Now.AngularDamping);
    }
    if (Now.GravityScale != Was.GravityScale)
    {
        // A body that hovers asleep wakes to fall
        b3Body_SetGravityScale(Id, Now.GravityScale);
        b3Body_SetAwake(Id, true);
    }
    if (Now.bBullet != Was.bBullet)
    {
        b3Body_SetBullet(Id, Now.bBullet);
    }
    if (New.IsSet() && Now.Velocity != Was.Velocity)
    {
        b3Body_SetLinearVelocity(Id, ToMeters(Now.Velocity));
    }
    if (New.IsSet() && Now.AngularVelocity != Was.AngularVelocity)
    {
        b3Body_SetAngularVelocity(Id, ToRadians(Now.AngularVelocity));
    }
    if (Now.bFixedRotation != Was.bFixedRotation)
    {
        b3MotionLocks Locks = b3Body_GetMotionLocks(Id);
        Locks.angularX = Now.bFixedRotation;
        Locks.angularY = Now.bFixedRotation;
        Locks.angularZ = Now.bFixedRotation;
        b3Body_SetMotionLocks(Id, Locks);
    }
}

void LBox3DLibrary::SetWheel(b3JointId Joint, const CWheel3DComponent& Wheel)
{
    // Without a spring the wheel is held rigidly, so it has no travel either
    const bool bSprings = Wheel.SuspensionFrequency > 0.0f;
    const float Travel = bSprings ? ToMeters(Wheel.SuspensionTravel) : 0.0f;
    b3WheelJoint_EnableSuspension(Joint, bSprings);
    b3WheelJoint_SetSuspensionHertz(Joint, Wheel.SuspensionFrequency);
    b3WheelJoint_SetSuspensionDampingRatio(Joint, Wheel.SuspensionDamping);
    b3WheelJoint_SetSuspensionLimits(Joint, -Travel, Travel);
    b3WheelJoint_EnableSpinMotor(Joint, Wheel.MaxMotorTorque > 0.0f);
    b3WheelJoint_SetMaxSpinTorque(Joint, Wheel.MaxMotorTorque);
    b3WheelJoint_SetSpinMotorSpeed(Joint, LMathLibrary::DegreesToRadians(Wheel.MotorSpeed));

    // It steers no further than its largest angle
    const float MaxSteering = LMathLibrary::DegreesToRadians(Wheel.MaxSteeringAngle);
    const float Steering = LMathLibrary::Clamp(LMathLibrary::DegreesToRadians(Wheel.SteeringAngle), -MaxSteering, MaxSteering);
    b3WheelJoint_EnableSteering(Joint, Wheel.bSteering);
    b3WheelJoint_SetSteeringHertz(Joint, Wheel.SteeringFrequency);
    b3WheelJoint_SetMaxSteeringTorque(Joint, Wheel.MaxSteeringTorque);
    b3WheelJoint_SetSteeringLimits(Joint, -MaxSteering, MaxSteering);
    b3WheelJoint_SetTargetSteeringAngle(Joint, Steering);
}

void LBox3DLibrary::SetHinge(b3JointId Joint, const CJoint3DComponent& Hinge)
{
    b3RevoluteJoint_EnableLimit(Joint, Hinge.bLimited);
    b3RevoluteJoint_SetLimits(Joint, LMathLibrary::DegreesToRadians(LMathLibrary::Min(Hinge.LowerAngle, 0.0f)),
        LMathLibrary::DegreesToRadians(LMathLibrary::Max(Hinge.UpperAngle, 0.0f)));
    b3RevoluteJoint_EnableMotor(Joint, Hinge.MaxMotorTorque > 0.0f);
    b3RevoluteJoint_SetMaxMotorTorque(Joint, Hinge.MaxMotorTorque);
    b3RevoluteJoint_SetMotorSpeed(Joint, LMathLibrary::DegreesToRadians(Hinge.MotorSpeed));
}

double LBox3DLibrary::GetInertiaDensityScale(b3BodyId Id)
{
    // The inertia of the shapes about their common center of mass, summed in double precision
    TArray<b3MassData> Masses;
    double Mass = 0.0;
    FDoubleVector Center;
    for (const b3ShapeId Shape : GetShapes(Id))
    {
        const b3MassData& Data = Masses.Emplace(b3Shape_ComputeMassData(Shape));
        Mass += Data.mass;
        Center += FDoubleVector(Data.center.x, Data.center.y, Data.center.z) * static_cast<double>(Data.mass);
    }
    if (Mass <= 0.0)
    {
        return 1.0;
    }
    double Inertia[3][3]{};
    for (const b3MassData& Data : Masses)
    {
        const b3Vec3 Columns[3] = {Data.inertia.cx, Data.inertia.cy, Data.inertia.cz};
        // Indexed by row and column, so the offset from the center is an array
        const double Offset[3] = {
            Data.center.x - Center.X / Mass, Data.center.y - Center.Y / Mass, Data.center.z - Center.Z / Mass};
        const double Squared = Offset[0] * Offset[0] + Offset[1] * Offset[1] + Offset[2] * Offset[2];
        for (int32 Column = 0; Column < 3; ++Column)
        {
            const double Values[3] = {Columns[Column].x, Columns[Column].y, Columns[Column].z};
            for (int32 Row = 0; Row < 3; ++Row)
            {
                Inertia[Column][Row] +=
                    Values[Row] + Data.mass * ((Row == Column ? Squared : 0.0) - Offset[Row] * Offset[Column]);
            }
        }
    }
    const double Determinant = Inertia[0][0] * (Inertia[1][1] * Inertia[2][2] - Inertia[2][1] * Inertia[1][2])
        - Inertia[1][0] * (Inertia[0][1] * Inertia[2][2] - Inertia[2][1] * Inertia[0][2])
        + Inertia[2][0] * (Inertia[0][1] * Inertia[1][2] - Inertia[1][1] * Inertia[0][2]);

    // Inertia grows with density, so its determinant with the cube of it
    return Determinant <= MaxInertiaDeterminant ? 1.0 : LMathLibrary::Cbrt(MaxInertiaDeterminant / Determinant);
}

b3HullData* LBox3DLibrary::MakeHull(TArrayView<const FVector> Points)
{
    TArray<b3Vec3> Meters;
    for (const FVector& Point : Points)
    {
        Meters.Add(ToMeters(Point));
    }

    // A hull of many small faces can still have too many edges
    b3HullData* Hull = nullptr;
    for (int32 Corners = MaxHullCorners; Hull == nullptr && Corners >= MinHullCorners; Corners /= 2)
    {
        Hull = b3CreateHull(Meters.GetData(), Meters.Num(), Corners);
    }
    return Hull;
}

b3MeshData* LBox3DLibrary::MakeTriangles(const FMeshData& Mesh, int32 Part)
{
    // Only the corners the full mesh's triangles of the body or the part use, each once
    const TArray<int32> Triangles = LMeshesLibrary::GetFullTriangles(Mesh, Part);
    TArray<int32> Remap;
    Remap.SetNum(Mesh.Vertices.Num());
    for (int32& Index : Remap)
    {
        Index = IndexNone;
    }
    TArray<b3Vec3> Corners;
    TArray<int32> Indices;
    for (const int32 Triangle : Triangles)
    {
        // Box3D takes the front of a triangle the other way around than the renderer does
        for (const int32 Corner : {0, 2, 1})
        {
            const int32 Vertex = static_cast<int32>(Mesh.Indices[Triangle * 3 + Corner]);
            if (Remap[Vertex] == IndexNone)
            {
                Remap[Vertex] = Corners.Num();
                Corners.Add(ToMeters(Mesh.Vertices[Vertex].Position));
            }
            Indices.Add(Remap[Vertex]);
        }
    }

    // Split corners are joined so neighboring triangles share edges and bodies slide smoothly
    b3MeshDef Definition;
    Definition.vertices = Corners.GetData();
    Definition.indices = Indices.GetData();
    Definition.vertexCount = Corners.Num();
    Definition.triangleCount = Triangles.Num();
    Definition.weldVertices = true;
    Definition.weldTolerance = WeldTolerance;
    Definition.identifyEdges = true;
    return b3CreateMesh(&Definition, nullptr, 0);
}

b3HeightFieldData* LBox3DLibrary::MakeHeightField(const FGrayImage& Map, const CCollider3DComponent& Collider)
{
    // The field's x axis runs down the image rows toward +X, its z axis along each row toward -Y
    TArray<float> Heights;
    Heights.SetNum(Map.Height * Map.Width);
    for (int32 Column = 0; Column < Map.Width; ++Column)
    {
        for (int32 Row = 0; Row < Map.Height; ++Row)
        {
            Heights[Column * Map.Height + Row] = ToMeters(Map.GetHeight(Column, Row, Collider.HeightRange));
        }
    }

    // Its cells follow the same order, so the image's hole cells are turned the same way
    TArray<uint8> Cells;
    if (Map.HasHoles())
    {
        Cells.SetNum(Map.Holes.Num());
        for (int32 Column = 0; Column < Map.Width - 1; ++Column)
        {
            for (int32 Row = 0; Row < Map.Height - 1; ++Row)
            {
                Cells[Column * (Map.Height - 1) + Row] = Map.IsHole(Column, Row) ? B3_HEIGHT_FIELD_HOLE : 0;
            }
        }
    }
    const FVector2 Cell = FVector2(Collider.Size.X / static_cast<float>(Map.Height - 1), Collider.Size.Y / static_cast<float>(Map.Width - 1));
    b3HeightFieldDef Field;
    Field.heights = Heights.GetData();
    Field.materialIndices = Cells.IsEmpty() ? nullptr : Cells.GetData();
    Field.scale = b3Vec3(ToMeters(Cell.X), 1.0f, ToMeters(Cell.Y));
    Field.countX = Map.Height;
    Field.countZ = Map.Width;
    Field.globalMinimumHeight = ToMeters(Collider.HeightRange.X);
    Field.globalMaximumHeight = ToMeters(Collider.HeightRange.Y);
    return b3CreateHeightField(&Field);
}

void LBox3DLibrary::GetTouchPlace(const b3ContactBeginTouchEvent& Event, b3Pos& OutPoint, b3Vec3& OutNormal)
{
    // So a box flat on the ground touches at its center
    const b3Pos CenterA = b3Body_GetPosition(b3Shape_GetBody(Event.shapeIdA));
    const b3Pos CenterB = b3Body_GetPosition(b3Shape_GetBody(Event.shapeIdB));
    OutPoint = b3OffsetPos(CenterA, b3MulSV(0.5f, b3SubPos(CenterB, CenterA)));
    OutNormal = b3Normalize(b3SubPos(CenterB, CenterA));
    if (!b3Contact_IsValid(Event.contactId))
    {
        return;
    }
    const b3ContactData Data = b3Contact_GetData(Event.contactId);
    int32 Deepest = IndexNone;
    float Least = FLT_MAX;
    for (int32 Manifold = 0; Manifold < Data.manifoldCount; ++Manifold)
    {
        for (int32 Corner = 0; Corner < Data.manifolds[Manifold].pointCount; ++Corner)
        {
            if (Data.manifolds[Manifold].points[Corner].separation < Least)
            {
                Least = Data.manifolds[Manifold].points[Corner].separation;
                Deepest = Manifold;
            }
        }
    }
    if (Deepest == IndexNone)
    {
        return;
    }
    const b3Manifold& Manifold = Data.manifolds[Deepest];
    b3Vec3 Sum = b3Vec3(0.0f, 0.0f, 0.0f);
    for (int32 Corner = 0; Corner < Manifold.pointCount; ++Corner)
    {
        Sum = b3Add(Sum, Manifold.points[Corner].anchorA);
    }
    const b3Pos Center = b3Body_GetWorldCenterOfMass(b3Shape_GetBody(Data.shapeIdA));
    OutPoint = b3OffsetPos(Center, b3MulSV(1.0f / static_cast<float>(Manifold.pointCount), Sum));
    OutNormal = B3_ID_EQUALS(Data.shapeIdA, Event.shapeIdA) ? Manifold.normal : b3Neg(Manifold.normal);
}

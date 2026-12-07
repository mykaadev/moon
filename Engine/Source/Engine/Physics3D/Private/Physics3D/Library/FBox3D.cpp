#include "Physics3D/Library/FBox3D.h"

#include "Meshes/Library/FMeshes.h"

/** Centimeters in a meter: the engine measures in centimeters, the physics in meters */
static constexpr float CentimetersPerMeter = 100.0f;

/** Meters in a centimeter, in double precision for world positions */
static constexpr double MetersPerCentimeter = 1.0 / static_cast<double>(CentimetersPerMeter);

/** The most corners a convex hull keeps; a rounded hull of this many corners stays within Box3D's limit of 255 half edges */
static constexpr int32 MaxHullCorners = 40;

/** The fewest corners a convex hull is tried with, when a hull of more corners has too many edges */
static constexpr int32 MinHullCorners = 8;

/** How close two corners of a mesh's triangles are joined, in meters, so the triangles share their edges */
static constexpr float WeldTolerance = 0.001f;

/** The largest determinant of a dynamic body's rotational inertia, in (kg m²)³, that Box3D's single precision holds with room to spare */
static constexpr double MaxInertiaDeterminant = 1.0e36;

float FBox3D::ToMeters(float Centimeters)
{
    return Centimeters / CentimetersPerMeter;
}

b3Vec3 FBox3D::ToMeters(const FVector& Value)
{
    return {ToMeters(Value.X), ToMeters(Value.Y), ToMeters(Value.Z)};
}

float FBox3D::FromMeters(float Meters)
{
    return Meters * CentimetersPerMeter;
}

FVector FBox3D::FromMeters(b3Vec3 Value)
{
    return FromDirection(Value) * CentimetersPerMeter;
}

FDoubleVector FBox3D::ToWorldMeters(const FVector& Offset)
{
    const double Centimeters = CentimetersPerMeter;
    return {static_cast<double>(Offset.X) / Centimeters, static_cast<double>(Offset.Y) / Centimeters,
        static_cast<double>(Offset.Z) / Centimeters};
}

b3Pos FBox3D::ToPosition(const FDoubleVector& Origin, const FVector& Location)
{
    const FDoubleVector Position = Origin + FDoubleVector::From(Location) * MetersPerCentimeter;
    return {Position.X, Position.Y, Position.Z};
}

FVector FBox3D::FromPosition(const FDoubleVector& Origin, b3Pos Position)
{
    // The difference stays in double precision until it is small
    const FDoubleVector Offset{Position.x - Origin.X, Position.y - Origin.Y, Position.z - Origin.Z};
    return (Offset * static_cast<double>(CentimetersPerMeter)).ToVector();
}

b3Quat FBox3D::ToQuat(const FQuat& Rotation)
{
    return b3NormalizeQuat({{Rotation.X, Rotation.Y, Rotation.Z}, Rotation.W});
}

FQuat FBox3D::FromQuat(b3Quat Rotation)
{
    return {Rotation.v.x, Rotation.v.y, Rotation.v.z, Rotation.s};
}

b3Quat FBox3D::GetFrameAlong(const FVector& Axis)
{
    return ToQuat(FQuat::FromTo(FVector::Up(), Axis.IsNearlyZero() ? FVector::Up() : Axis.GetSafeNormal()));
}

b3Vec3 FBox3D::ToRadians(const FVector& DegreesPerSecond)
{
    return {FMath::DegreesToRadians(DegreesPerSecond.X), FMath::DegreesToRadians(DegreesPerSecond.Y),
        FMath::DegreesToRadians(DegreesPerSecond.Z)};
}

FVector FBox3D::FromRadians(b3Vec3 RadiansPerSecond)
{
    return {FMath::RadiansToDegrees(RadiansPerSecond.x), FMath::RadiansToDegrees(RadiansPerSecond.y),
        FMath::RadiansToDegrees(RadiansPerSecond.z)};
}

FCollider3DComponent FBox3D::GetScaledCollider(const FCollider3DComponent& Collider, const FVector& Scale)
{
    if (Collider.Shape == ECollider3DShape::Mesh)
    {
        return Collider;
    }
    const FVector Size = Scale.GetAbs();
    FCollider3DComponent Scaled = Collider;
    Scaled.Offset = Collider.Offset * Scale;
    switch (Collider.Shape)
    {
    case ECollider3DShape::Sphere: Scaled.Radius = Collider.Radius * Size.GetMin(); break;
    case ECollider3DShape::Box:    Scaled.Size = Collider.Size * Size; break;
    case ECollider3DShape::Capsule:
        Scaled.Radius = Collider.Radius * FMath::Min(Size.X, Size.Y);
        Scaled.Height = Collider.Height * Size.Z;
        break;
    case ECollider3DShape::HeightField:
        Scaled.Size = {Collider.Size.X * Size.X, Collider.Size.Y * Size.Y, Collider.Size.Z};
        Scaled.HeightRange = Collider.HeightRange * Size.Z;
        break;
    case ECollider3DShape::Mesh: break;
    }
    return Scaled;
}

bool FBox3D::IsStretched(const FCollider3DComponent& Collider, const FVector& Scale)
{
    switch (Collider.Shape)
    {
    case ECollider3DShape::Sphere:      return IsUneven(Scale);
    case ECollider3DShape::Capsule:     return IsUneven({Scale.X, Scale.Y, Scale.X});
    case ECollider3DShape::Box:
    case ECollider3DShape::Mesh:
    case ECollider3DShape::HeightField: return false;
    }
    return false;
}

bool FBox3D::IsUneven(const FVector& Scale)
{
    const FVector Size = Scale.GetAbs();
    return Size.GetMax() > Size.GetMin() * 1.01f;
}

b3WorldTransform FBox3D::GetBodyPlacement(
    const FDoubleVector& Origin, const FTransform& Placed, const TOptional<FCollider3DComponent>& Collider)
{
    if (!Collider.IsSet() || Collider->Shape != ECollider3DShape::HeightField)
    {
        return {ToPosition(Origin, Placed.Location), ToQuat(Placed.Rotation)};
    }

    // A quarter turn about X lays the field's up axis, y, along Z, and its rows, z, along -Y
    const FVector Corner = Collider->Offset + FVector{-Collider->Size.X * 0.5f, Collider->Size.Y * 0.5f, 0.0f};
    const FQuat Lay = FQuat::FromAxisAngle(FVector::Forward(), FMath::Pi * 0.5f);
    return {ToPosition(Origin, Placed.Location + Placed.Rotation.RotateVector(Corner)), ToQuat(Placed.Rotation * Lay)};
}

b3BodyType FBox3D::GetType(const TOptional<FBody3DComponent>& Settings, const TOptional<FCollider3DComponent>& Collider)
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

TArray<b3ShapeId> FBox3D::GetShapes(b3BodyId Id)
{
    TArray<b3ShapeId> Shapes;
    Shapes.SetNum(b3Body_GetShapeCount(Id));
    b3Body_GetShapes(Id, Shapes.GetData(), Shapes.Num());
    return Shapes;
}

void FBox3D::AddRoundShape(b3BodyId Id, const b3ShapeDef& Shape, b3Vec3 Start, b3Vec3 End, float Radius)
{
    if (Start.x == End.x && Start.y == End.y && Start.z == End.z)
    {
        const b3Sphere Sphere{.center = Start, .radius = Radius};
        b3CreateSphereShape(Id, &Shape, &Sphere);
        return;
    }
    const b3Capsule Capsule{.center1 = Start, .center2 = End, .radius = Radius};
    b3CreateCapsuleShape(Id, &Shape, &Capsule);
}

TArray<b3JointId> FBox3D::GetJoints(b3BodyId Id)
{
    TArray<b3JointId> Joints;
    Joints.SetNum(b3Body_GetJointCount(Id));
    b3Body_GetJoints(Id, Joints.GetData(), Joints.Num());
    return Joints;
}

b3BodyDef FBox3D::MakeBodyDef(const FDoubleVector& Origin, const FTransform& Placed, uint32 Number,
    const TOptional<FBody3DComponent>& Settings, const TOptional<FCollider3DComponent>& Collider, bool bWheel)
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

b3WheelJointDef FBox3D::MakeWheelJointDef(const FWheel3DComponent& Wheel, uint32 Number, b3BodyId Own,
    const FTransform& Placed, b3BodyId Parent, const FTransform& ParentPlaced)
{
    // The frame on the parent springs along x, the parent's up axis, and turns about z, its right axis
    const b3Matrix3 Axes{.cx = {0.0f, 0.0f, 1.0f}, .cy = {1.0f, 0.0f, 0.0f}, .cz = {0.0f, 1.0f, 0.0f}};
    const b3Quat FrameOnParent = b3MakeQuatFromMatrix(&Axes);
    const float Travel = Wheel.SuspensionFrequency > 0.0f ? ToMeters(Wheel.SuspensionTravel) : 0.0f;
    const float MaxSteering = FMath::DegreesToRadians(Wheel.MaxSteeringAngle);
    const FVector OnParent = ParentPlaced.Rotation.Inverse().RotateVector(Placed.Location - ParentPlaced.Location);
    b3WheelJointDef Definition = b3DefaultWheelJointDef();
    Definition.base.userData = ToUserData(Number);
    Definition.base.bodyIdA = Parent;
    Definition.base.bodyIdB = Own;
    Definition.base.localFrameA.p = ToMeters(OnParent);
    Definition.base.localFrameA.q = FrameOnParent;
    Definition.base.localFrameB.p = {0.0f, 0.0f, 0.0f};
    Definition.base.localFrameB.q =
        b3InvMulQuat(ToQuat(Placed.Rotation), b3MulQuat(ToQuat(ParentPlaced.Rotation), FrameOnParent));
    Definition.enableSuspensionSpring = Wheel.SuspensionFrequency > 0.0f;
    Definition.suspensionHertz = Wheel.SuspensionFrequency;
    Definition.suspensionDampingRatio = Wheel.SuspensionDamping;
    Definition.enableSuspensionLimit = true;
    Definition.lowerSuspensionLimit = -Travel;
    Definition.upperSuspensionLimit = Travel;
    Definition.enableSpinMotor = Wheel.MaxMotorTorque > 0.0f;
    Definition.maxSpinTorque = Wheel.MaxMotorTorque;
    Definition.spinSpeed = FMath::DegreesToRadians(Wheel.MotorSpeed);
    Definition.enableSteering = Wheel.bSteering;
    Definition.steeringHertz = Wheel.SteeringFrequency;
    Definition.maxSteeringTorque = Wheel.MaxSteeringTorque;
    Definition.targetSteeringAngle = GetSteering(Wheel);
    Definition.enableSteeringLimit = true;
    Definition.lowerSteeringLimit = -MaxSteering;
    Definition.upperSteeringLimit = MaxSteering;
    return Definition;
}

float FBox3D::GetSteering(const FWheel3DComponent& Wheel)
{
    const float MaxSteering = FMath::DegreesToRadians(Wheel.MaxSteeringAngle);
    return FMath::Clamp(FMath::DegreesToRadians(Wheel.SteeringAngle), -MaxSteering, MaxSteering);
}

void* FBox3D::ToUserData(uint32 Number)
{
    return reinterpret_cast<void*>(static_cast<uintptr_t>(Number));
}

uint32 FBox3D::FromUserData(void* UserData)
{
    return static_cast<uint32>(reinterpret_cast<uintptr_t>(UserData));
}

float FBox3D::OnCastHit(b3ShapeId Shape, b3Pos Point, b3Vec3 Normal, float Fraction, uint64_t, int, int, void* Context)
{
    FCast& Cast = *static_cast<FCast*>(Context);
    if (b3Shape_IsSensor(Shape) || b3StoreBodyId(b3Shape_GetBody(Shape)) == Cast.IgnoredBody)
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

b3QueryFilter FBox3D::GetQueryFilter(uint64 Layers)
{
    b3QueryFilter Filter = b3DefaultQueryFilter();
    Filter.maskBits = Layers;
    return Filter;
}

bool FBox3D::OnOverlap(b3ShapeId Shape, void* Context)
{
    if (!b3Shape_IsSensor(Shape))
    {
        static_cast<TArray<uint64>*>(Context)->Add(b3StoreShapeId(Shape));
    }
    return true;
}

void FBox3D::SetChangedSettings(
    b3BodyId Id, const TOptional<FBody3DComponent>& Old, const TOptional<FBody3DComponent>& New)
{
    const FBody3DComponent Was = Old.Get(FBody3DComponent{});
    const FBody3DComponent Now = New.Get(FBody3DComponent{});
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
        b3Body_SetGravityScale(Id, Now.GravityScale);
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

void FBox3D::SetChangedWheelDrive(
    b3JointId Joint, const FWheel3DComponent& Old, const FWheel3DComponent& New, float Steering)
{
    if (New.MotorSpeed != Old.MotorSpeed)
    {
        b3WheelJoint_SetSpinMotorSpeed(Joint, FMath::DegreesToRadians(New.MotorSpeed));
        b3Joint_WakeBodies(Joint);
    }
    if (New.MaxMotorTorque != Old.MaxMotorTorque)
    {
        b3WheelJoint_EnableSpinMotor(Joint, New.MaxMotorTorque > 0.0f);
        b3WheelJoint_SetMaxSpinTorque(Joint, New.MaxMotorTorque);
        b3Joint_WakeBodies(Joint);
    }
    if (New.SteeringAngle != Old.SteeringAngle)
    {
        b3WheelJoint_SetTargetSteeringAngle(Joint, Steering);
        b3Joint_WakeBodies(Joint);
    }
}

void FBox3D::SetChangedHingeDrive(b3JointId Joint, const FJoint3DComponent& Old, const FJoint3DComponent& New)
{
    if (New.MotorSpeed != Old.MotorSpeed)
    {
        b3RevoluteJoint_SetMotorSpeed(Joint, FMath::DegreesToRadians(New.MotorSpeed));
        b3Joint_WakeBodies(Joint);
    }
    if (New.MaxMotorTorque != Old.MaxMotorTorque)
    {
        b3RevoluteJoint_EnableMotor(Joint, New.MaxMotorTorque > 0.0f);
        b3RevoluteJoint_SetMaxMotorTorque(Joint, New.MaxMotorTorque);
        b3Joint_WakeBodies(Joint);
    }
}

double FBox3D::GetInertiaDensityScale(b3BodyId Id)
{
    // The inertia of the shapes about their common center of mass, summed in double precision as Box3D sums it in single
    TArray<b3MassData> Masses;
    double Mass = 0.0;
    FDoubleVector Center{};
    for (const b3ShapeId Shape : GetShapes(Id))
    {
        const b3MassData& Data = Masses.Emplace(b3Shape_ComputeMassData(Shape));
        Mass += Data.mass;
        Center += FDoubleVector{Data.center.x, Data.center.y, Data.center.z} * static_cast<double>(Data.mass);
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
    return Determinant <= MaxInertiaDeterminant ? 1.0 : FMath::Cbrt(MaxInertiaDeterminant / Determinant);
}

b3HullData* FBox3D::MakeHull(TArrayView<const FVector> Points)
{
    TArray<b3Vec3> Meters;
    for (const FVector& Point : Points)
    {
        Meters.Add(ToMeters(Point));
    }

    // A hull of many small faces can still have too many edges for Box3D; one of fewer corners then fits
    b3HullData* Hull = nullptr;
    for (int32 Corners = MaxHullCorners; Hull == nullptr && Corners >= MinHullCorners; Corners /= 2)
    {
        Hull = b3CreateHull(Meters.GetData(), Meters.Num(), Corners);
    }
    return Hull;
}

b3MeshData* FBox3D::MakeTriangles(const FMeshData& Mesh, int32 Part)
{
    // Only the corners the full mesh's triangles of the body or the part use, each once
    const TArray<int32> Triangles = FMeshes::GetFullTriangles(Mesh, Part);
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
        for (int32 Corner = 0; Corner < 3; ++Corner)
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

    // Corners split for their normals or texture are joined, so neighboring triangles share edges and a body slides across them smoothly
    b3MeshDef Definition{};
    Definition.vertices = Corners.GetData();
    Definition.indices = Indices.GetData();
    Definition.vertexCount = Corners.Num();
    Definition.triangleCount = Triangles.Num();
    Definition.weldVertices = true;
    Definition.weldTolerance = WeldTolerance;
    Definition.identifyEdges = true;
    return b3CreateMesh(&Definition, nullptr, 0);
}

b3HeightFieldData* FBox3D::MakeHeightField(const FGrayImage& Map, const FCollider3DComponent& Collider)
{
    // The field's own x axis runs down the image's rows, toward +X, and its z axis along
    // each row, toward -Y; a row of the field along z is a column of the image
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
    const FVector2 Cell{
        Collider.Size.X / static_cast<float>(Map.Height - 1), Collider.Size.Y / static_cast<float>(Map.Width - 1)};
    b3HeightFieldDef Field{};
    Field.heights = Heights.GetData();
    Field.materialIndices = Cells.IsEmpty() ? nullptr : Cells.GetData();
    Field.scale = {ToMeters(Cell.X), 1.0f, ToMeters(Cell.Y)};
    Field.countX = Map.Height;
    Field.countZ = Map.Width;
    Field.globalMinimumHeight = ToMeters(Collider.HeightRange.X);
    Field.globalMaximumHeight = ToMeters(Collider.HeightRange.Y);
    return b3CreateHeightField(&Field);
}

void FBox3D::GetTouchPlace(const b3ContactBeginTouchEvent& Event, b3Pos& OutPoint, b3Vec3& OutNormal)
{
    // So a box flat on the ground touches at its center, not at a corner; between the two bodies when the contact has no points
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
    b3Vec3 Sum{0.0f, 0.0f, 0.0f};
    for (int32 Corner = 0; Corner < Manifold.pointCount; ++Corner)
    {
        Sum = b3Add(Sum, Manifold.points[Corner].anchorA);
    }
    const b3Pos Center = b3Body_GetWorldCenterOfMass(b3Shape_GetBody(Data.shapeIdA));
    OutPoint = b3OffsetPos(Center, b3MulSV(1.0f / static_cast<float>(Manifold.pointCount), Sum));
    OutNormal = B3_ID_EQUALS(Data.shapeIdA, Event.shapeIdA) ? Manifold.normal : b3Neg(Manifold.normal);
}

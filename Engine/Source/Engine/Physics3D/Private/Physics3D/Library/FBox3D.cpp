#include "Physics3D/Library/FBox3D.h"

#include "Meshes/Library/FMeshes.h"
#include "Physics3D/MPhysics3D.h"

/** Meters in a centimeter, in double precision for world positions */
static constexpr double MetersPerCentimeter = 1.0 / static_cast<double>(MPhysics3D::CentimetersPerMeter);

/** The most corners a convex hull keeps; a rounded hull of this many corners stays within Box3D's limit of 255 half edges */
static constexpr int32 MaxHullCorners = 40;

/** The fewest corners a convex hull is tried with, when a hull of more corners has too many edges */
static constexpr int32 MinHullCorners = 8;

/** How close two corners of a mesh's triangles are joined, in meters, so the triangles share their edges */
static constexpr float WeldTolerance = 0.001f;

/** The largest determinant of a dynamic body's rotational inertia, in (kg m²)³, that Box3D's single precision holds with room to spare */
static constexpr double MaxInertiaDeterminant = 1.0e36;

b3Vec3 FBox3D::ToMeters(const FVector& Value)
{
    return {Value.X / MPhysics3D::CentimetersPerMeter, Value.Y / MPhysics3D::CentimetersPerMeter, Value.Z / MPhysics3D::CentimetersPerMeter};
}

FVector FBox3D::FromMeters(b3Vec3 Value)
{
    return {Value.x * MPhysics3D::CentimetersPerMeter, Value.y * MPhysics3D::CentimetersPerMeter, Value.z * MPhysics3D::CentimetersPerMeter};
}

b3Pos FBox3D::ToPosition(const double (&Origin)[3], const FVector& Location)
{
    return {Origin[0] + static_cast<double>(Location.X) * MetersPerCentimeter, Origin[1] + static_cast<double>(Location.Y) * MetersPerCentimeter, Origin[2] + static_cast<double>(Location.Z) * MetersPerCentimeter};
}

FVector FBox3D::FromPosition(const double (&Origin)[3], b3Pos Position)
{
    // The difference stays in double precision until it is small
    const double CentimetersPerMeter = MPhysics3D::CentimetersPerMeter;
    return {static_cast<float>((Position.x - Origin[0]) * CentimetersPerMeter), static_cast<float>((Position.y - Origin[1]) * CentimetersPerMeter), static_cast<float>((Position.z - Origin[2]) * CentimetersPerMeter)};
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
    // Half way between up and the axis; straight down turns half a turn about forward
    const FVector Direction = Axis.IsNearlyZero() ? FVector::Up() : Axis.GetSafeNormal();
    const float Dot = FVector::DotProduct(FVector::Up(), Direction);
    if (Dot < -0.9999f)
    {
        return ToQuat(FQuat::FromAxisAngle(FVector::Forward(), FMath::Pi));
    }
    const FVector Cross = FVector::CrossProduct(FVector::Up(), Direction);
    return ToQuat({Cross.X, Cross.Y, Cross.Z, 1.0f + Dot});
}

b3Vec3 FBox3D::ToRadians(const FVector& DegreesPerSecond)
{
    return {FMath::DegreesToRadians(DegreesPerSecond.X), FMath::DegreesToRadians(DegreesPerSecond.Y), FMath::DegreesToRadians(DegreesPerSecond.Z)};
}

FVector FBox3D::FromRadians(b3Vec3 RadiansPerSecond)
{
    return {FMath::RadiansToDegrees(RadiansPerSecond.x), FMath::RadiansToDegrees(RadiansPerSecond.y), FMath::RadiansToDegrees(RadiansPerSecond.z)};
}

FCollider3DComponent FBox3D::GetScaledCollider(const FCollider3DComponent& Collider, const FVector& Scale)
{
    if (Collider.Shape == ECollider3DShape::Mesh)
    {
        return Collider;
    }
    const FVector Size{FMath::Abs(Scale.X), FMath::Abs(Scale.Y), FMath::Abs(Scale.Z)};
    FCollider3DComponent Scaled = Collider;
    Scaled.Offset = {Collider.Offset.X * Scale.X, Collider.Offset.Y * Scale.Y, Collider.Offset.Z * Scale.Z};
    switch (Collider.Shape)
    {
    case ECollider3DShape::Sphere:
        Scaled.Radius = Collider.Radius * FMath::Min(FMath::Min(Size.X, Size.Y), Size.Z);
        break;
    case ECollider3DShape::Box:
        Scaled.Size = {Collider.Size.X * Size.X, Collider.Size.Y * Size.Y, Collider.Size.Z * Size.Z};
        break;
    case ECollider3DShape::Capsule:
        Scaled.Radius = Collider.Radius * FMath::Min(Size.X, Size.Y);
        Scaled.Height = Collider.Height * Size.Z;
        break;
    case ECollider3DShape::HeightField:
        Scaled.Size = {Collider.Size.X * Size.X, Collider.Size.Y * Size.Y, Collider.Size.Z};
        Scaled.HeightRange = Collider.HeightRange * Size.Z;
        break;
    case ECollider3DShape::Mesh:
        break;
    }
    return Scaled;
}

bool FBox3D::IsStretched(const FCollider3DComponent& Collider, const FVector& Scale)
{
    switch (Collider.Shape)
    {
    case ECollider3DShape::Sphere:
        return IsUneven(Scale);
    case ECollider3DShape::Capsule:
        return IsUneven({Scale.X, Scale.Y, Scale.X});
    case ECollider3DShape::Box:
    case ECollider3DShape::Mesh:
    case ECollider3DShape::HeightField:
        return false;
    }
    return false;
}

bool FBox3D::IsUneven(const FVector& Scale)
{
    const FVector Size{FMath::Abs(Scale.X), FMath::Abs(Scale.Y), FMath::Abs(Scale.Z)};
    return FMath::Max(FMath::Max(Size.X, Size.Y), Size.Z) > FMath::Min(FMath::Min(Size.X, Size.Y), Size.Z) * 1.01f;
}

b3WorldTransform FBox3D::GetBodyPlacement(const double (&Origin)[3], const FTransform& Placed, const TOptional<FCollider3DComponent>& Collider)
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
    case EBody3DType::Static:
        return b3_staticBody;
    case EBody3DType::Kinematic:
        return b3_kinematicBody;
    case EBody3DType::Dynamic:
        return b3_dynamicBody;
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

float FBox3D::GetHeight(const FGrayImage& Map, int32 Row, int32 Column, const FVector2& Range)
{
    return Range.X + (Range.Y - Range.X) * static_cast<float>(Map.Pixels[Row * Map.Width + Column]) / 65535.0f;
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

void FBox3D::SetChangedSettings(b3BodyId Id, const TOptional<FBody3DComponent>& OldSettings, const TOptional<FBody3DComponent>& NewSettings)
{
    const FBody3DComponent Old = OldSettings.Get(FBody3DComponent{});
    const FBody3DComponent New = NewSettings.Get(FBody3DComponent{});
    if (New.LinearDamping != Old.LinearDamping)
    {
        b3Body_SetLinearDamping(Id, New.LinearDamping);
    }
    if (New.AngularDamping != Old.AngularDamping)
    {
        b3Body_SetAngularDamping(Id, New.AngularDamping);
    }
    if (New.GravityScale != Old.GravityScale)
    {
        b3Body_SetGravityScale(Id, New.GravityScale);
    }
    if (New.bBullet != Old.bBullet)
    {
        b3Body_SetBullet(Id, New.bBullet);
    }
    if (NewSettings.IsSet() && New.Velocity != Old.Velocity)
    {
        b3Body_SetLinearVelocity(Id, ToMeters(New.Velocity));
    }
    if (NewSettings.IsSet() && New.AngularVelocity != Old.AngularVelocity)
    {
        b3Body_SetAngularVelocity(Id, ToRadians(New.AngularVelocity));
    }
    if (New.bFixedRotation != Old.bFixedRotation)
    {
        b3MotionLocks Locks = b3Body_GetMotionLocks(Id);
        Locks.angularX = New.bFixedRotation;
        Locks.angularY = New.bFixedRotation;
        Locks.angularZ = New.bFixedRotation;
        b3Body_SetMotionLocks(Id, Locks);
    }
}

void FBox3D::SetChangedWheelDrive(b3JointId Joint, const FWheel3DComponent& Old, const FWheel3DComponent& New, float Steering)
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
    double Center[3]{};
    for (const b3ShapeId Shape : GetShapes(Id))
    {
        const b3MassData& Data = Masses.Emplace(b3Shape_ComputeMassData(Shape));
        Mass += Data.mass;
        Center[0] += static_cast<double>(Data.mass) * Data.center.x;
        Center[1] += static_cast<double>(Data.mass) * Data.center.y;
        Center[2] += static_cast<double>(Data.mass) * Data.center.z;
    }
    if (Mass <= 0.0)
    {
        return 1.0;
    }
    double Inertia[3][3]{};
    for (const b3MassData& Data : Masses)
    {
        const b3Vec3 Columns[3] = {Data.inertia.cx, Data.inertia.cy, Data.inertia.cz};
        const double Offset[3] = {Data.center.x - Center[0] / Mass, Data.center.y - Center[1] / Mass, Data.center.z - Center[2] / Mass};
        const double Squared = Offset[0] * Offset[0] + Offset[1] * Offset[1] + Offset[2] * Offset[2];
        for (int32 Column = 0; Column < 3; ++Column)
        {
            const double Values[3] = {Columns[Column].x, Columns[Column].y, Columns[Column].z};
            for (int32 Row = 0; Row < 3; ++Row)
            {
                Inertia[Column][Row] += Values[Row] + Data.mass * ((Row == Column ? Squared : 0.0) - Offset[Row] * Offset[Column]);
            }
        }
    }
    const double Determinant = Inertia[0][0] * (Inertia[1][1] * Inertia[2][2] - Inertia[2][1] * Inertia[1][2])
        - Inertia[1][0] * (Inertia[0][1] * Inertia[2][2] - Inertia[2][1] * Inertia[0][2])
        + Inertia[2][0] * (Inertia[0][1] * Inertia[1][2] - Inertia[1][1] * Inertia[0][2]);

    // Inertia grows with density, so its determinant with the cube of it
    return Determinant <= MaxInertiaDeterminant ? 1.0 : FMath::Pow(MaxInertiaDeterminant / Determinant, 1.0 / 3.0);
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
            Heights[Column * Map.Height + Row] = GetHeight(Map, Row, Column, Collider.HeightRange) / MPhysics3D::CentimetersPerMeter;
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
    const FVector2 Cell{Collider.Size.X / static_cast<float>(Map.Height - 1), Collider.Size.Y / static_cast<float>(Map.Width - 1)};
    b3HeightFieldDef Field{};
    Field.heights = Heights.GetData();
    Field.materialIndices = Cells.IsEmpty() ? nullptr : Cells.GetData();
    Field.scale = {Cell.X / MPhysics3D::CentimetersPerMeter, 1.0f, Cell.Y / MPhysics3D::CentimetersPerMeter};
    Field.countX = Map.Height;
    Field.countZ = Map.Width;
    Field.globalMinimumHeight = Collider.HeightRange.X / MPhysics3D::CentimetersPerMeter;
    Field.globalMaximumHeight = Collider.HeightRange.Y / MPhysics3D::CentimetersPerMeter;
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

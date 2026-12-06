#include "Physics3D/Library/FBox3D.h"

#include "Physics3D/MPhysics3D.h"

/** Meters in a centimeter, in double precision for world positions */
static constexpr double MetersPerCentimeter = 1.0 / static_cast<double>(MPhysics3D::CentimetersPerMeter);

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

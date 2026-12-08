#include "Physics3D/MPhysics3D.h"

#include "Physics3D/Library/FBox3D.h"

#include <box3d/box3d.h>

MEntity MPhysics3D::FindBodyEntity(uint64 BodyId) const
{
    const b3BodyId Id = b3LoadBodyId(BodyId);
    if (!b3Body_IsValid(Id))
    {
        return MEntity();
    }
    const int32* const Index = BodyIndices.Find(FBox3D::FromUserData(b3Body_GetUserData(Id)));
    return Index != nullptr && Bodies[*Index].BodyId == BodyId ? Bodies[*Index].Entity : MEntity();
}

MEntity MPhysics3D::FindShapeEntity(uint64 ShapeId) const
{
    const b3ShapeId Shape = b3LoadShapeId(ShapeId);
    if (!b3Shape_IsValid(Shape))
    {
        return MEntity();
    }
    return FindBodyEntity(b3StoreBodyId(b3Shape_GetBody(Shape)));
}

TOptional<FHit3D> MPhysics3D::CastRay(const FVector& From, const FVector& To, MEntity Ignored, uint64 Layers) const
{
    return CastProxy(From, To, nullptr, Ignored, Layers);
}

TOptional<FHit3D> MPhysics3D::CastSphere(
    const FVector& From, const FVector& To, float Radius, MEntity Ignored, uint64 Layers) const
{
    const b3Vec3 Center{0.0f, 0.0f, 0.0f};
    const b3ShapeProxy Ball{.points = &Center, .count = 1, .radius = FBox3D::ToMeters(Radius)};
    return CastProxy(From, To, &Ball, Ignored, Layers);
}

TArray<MEntity> MPhysics3D::OverlapSphere(const FVector& Center, float Radius, uint64 Layers) const
{
    const b3Vec3 Middle{0.0f, 0.0f, 0.0f};
    return OverlapProxy(
        Center, b3ShapeProxy{.points = &Middle, .count = 1, .radius = FBox3D::ToMeters(Radius)}, Layers);
}

TArray<MEntity> MPhysics3D::OverlapBox(
    const FVector& Center, const FVector& Size, const FQuat& Rotation, uint64 Layers) const
{
    // The box's eight corners, around its center
    TStaticArray<b3Vec3, 8> Corners;
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        Corners[Corner] = FBox3D::ToMeters(Rotation.RotateVector((Size * 0.5f).GetBoxCorner(Corner)));
    }
    return OverlapProxy(Center, b3ShapeProxy{.points = Corners.GetData(), .count = Corners.Num(), .radius = 0.0f}, Layers);
}

TOptional<FHit3D> MPhysics3D::CastProxy(
    const FVector& From, const FVector& To, const b3ShapeProxy* Proxy, MEntity Ignored, uint64 Layers) const
{
    FBox3D::FCast Cast;
    const FBody* const Skipped = FindBody(Ignored);
    Cast.IgnoredBody = Skipped != nullptr ? Skipped->BodyId : 0;
    const FVector Path = To - From;
    const b3WorldId World = b3LoadWorldId(WorldId);
    if (Proxy == nullptr)
    {
        b3World_CastRay(World, FBox3D::ToPosition(Origin, From), FBox3D::ToMeters(Path), FBox3D::GetQueryFilter(Layers),
            &FBox3D::OnCastHit, &Cast);
    }
    else
    {
        b3World_CastShape(World, FBox3D::ToPosition(Origin, From), Proxy, FBox3D::ToMeters(Path),
            FBox3D::GetQueryFilter(Layers), &FBox3D::OnCastHit, &Cast);
    }
    const MEntity Entity = Cast.bHit ? FindShapeEntity(b3StoreShapeId(Cast.Shape)) : MEntity();
    if (!Entity.IsValid())
    {
        return {};
    }
    return FHit3D{.Entity = Entity,
        .Point = FBox3D::FromPosition(Origin, Cast.Point),
        .Normal = FBox3D::FromDirection(Cast.Normal),
        .Distance = Path.Length() * Cast.Fraction};
}

TArray<MEntity> MPhysics3D::OverlapProxy(const FVector& Center, const b3ShapeProxy& Proxy, uint64 Layers) const
{
    TArray<uint64> Shapes;
    b3World_OverlapShape(b3LoadWorldId(WorldId), FBox3D::ToPosition(Origin, Center), &Proxy,
        FBox3D::GetQueryFilter(Layers), &FBox3D::OnOverlap, &Shapes);
    TArray<MEntity> Found;
    for (const uint64 Shape : Shapes)
    {
        if (const MEntity Entity = FindShapeEntity(Shape); Entity.IsValid())
        {
            Found.AddUnique(Entity);
        }
    }
    return Found;
}

uint64 MPhysics3D::GetLayerMask(FStringView Layer) const
{
    const int32 Index = LayerNames.Find(FString(Layer));
    if (Index == IndexNone)
    {
        return 0;
    }
    return Index < MaxLayers ? uint64{1} << Index : uint64{1};
}

uint64 MPhysics3D::AddLayer(FStringView Layer)
{
    // Past the last bit, a new name shares Default's, said once for each name
    if (!LayerNames.Contains(FString(Layer)))
    {
        if (LayerNames.Num() >= MaxLayers)
        {
            FLog::Error(LogPhysics3D,
                "The collider layer '{}' is one too many: there can be {} layers. It shares the layer Default.", Layer,
                MaxLayers);
        }
        LayerNames.Add(FString(Layer));
    }
    return GetLayerMask(Layer);
}

int32 MPhysics3D::GetShapeCount(MEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    return Body != nullptr ? b3Body_GetShapeCount(b3LoadBodyId(Body->BodyId)) : 0;
}

float MPhysics3D::GetMass(MEntity Entity) const
{
    const FBody* const Body = FindBody(Entity);
    return Body != nullptr ? b3Body_GetMass(b3LoadBodyId(Body->BodyId)) : 0.0f;
}

#include "Terrain/Library/FAreas.h"

#include "Components/Data/Components.h"
#include "Terrain/Components/TerrainComponents.h"
#include "World/MWorld.h"

TArray<FAreaCapsule> FAreas::Gather(MEntity Space, EAreaUse Use)
{
    TArray<FAreaCapsule> Areas;
    if (!Space.IsValid() || Space.GetWorld() == nullptr)
    {
        return Areas;
    }
    const FTransform SpaceTransform = Space.ComputeWorldTransform();
    if (Use == EAreaUse::Hole)
    {
        for (const MEntity Child : Space.GetChildren())
        {
            const FAreaComponent* const Area = Child.Find<FAreaComponent>();
            if (Area != nullptr && Area->Use == EAreaUse::Hole && Child.IsActive())
            {
                Areas.Add(MakeCapsule(Child, *Area, SpaceTransform));
            }
        }
        return Areas;
    }
    Space.GetWorld()->Each<FAreaComponent>([&Areas, &SpaceTransform](MEntity Entity, const FAreaComponent& Area)
        {
        if (Area.Use == EAreaUse::Clear && Entity.IsActive())
        {
            Areas.Add(MakeCapsule(Entity, Area, SpaceTransform));
        } });
    return Areas;
}

float FAreas::SignedDistance(const FAreaCapsule& Area, FVector2 Point)
{
    const FVector2 Along = Area.End - Area.Start;
    const float LengthSquared = Along.LengthSquared();
    const float Alpha = LengthSquared > FMath::SmallNumber ? FMath::Clamp(FVector2::DotProduct(Point - Area.Start, Along) / LengthSquared, 0.0f, 1.0f) : 0.0f;
    return FVector2::Distance(Point, Area.Start + Along * Alpha) - Area.Radius;
}

float FAreas::GetDensityFactor(TArrayView<const FAreaCapsule> Areas, FVector2 Point)
{
    float Factor = 1.0f;
    for (const FAreaCapsule& Area : Areas)
    {
        const float Distance = SignedDistance(Area, Point);
        if (Distance <= 0.0f)
        {
            return 0.0f;
        }
        if (Distance < Area.Falloff)
        {
            Factor *= Distance / Area.Falloff;
        }
    }
    return Factor;
}

FAreaCapsule FAreas::MakeCapsule(MEntity Entity, const FAreaComponent& Area, const FTransform& Space)
{
    const FTransform Local = Entity.ComputeWorldTransform().GetRelativeTo(Space);
    const FVector End = Local.Location + Local.Rotation.RotateVector(FVector::Forward()) * Area.Length;
    return {.Start = {Local.Location.X, Local.Location.Y}, .End = {End.X, End.Y}, .Radius = Area.Radius, .Falloff = Area.Use == EAreaUse::Clear ? Area.Falloff : 0.0f};
}

#include "Terrain/Library/FAreas.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugCategories.h"
#include "Terrain/Components/TerrainComponents.h"
#include "World/MWorld.h"

void FAreas::RegisterCategory(MDebugCategories& Categories)
{
    Categories.Register({
        .Name = FName::FromRuntime(Category),
        .Label = "Areas",
        .Group = "Terrain",
        .Color = ClearColor,
        .Legend = {{.Color = ClearColor, .Label = "Clear"}, {.Color = FalloffColor, .Label = "Clear falloff"},
            {.Color = HoleColor, .Label = "Hole"}},
    });
}

TArray<FAreaCapsule> FAreas::GatherHoles(MEntity Terrain)
{
    TArray<FAreaCapsule> Areas;
    if (!Terrain.IsValid())
    {
        return Areas;
    }
    const FTransform Space = Terrain.ComputeWorldTransform();
    for (const MEntity Child : Terrain.GetChildren())
    {
        const FAreaComponent* const Area = Child.FindComponent<FAreaComponent>();
        if (Area != nullptr && Area->Use == EAreaUse::Hole && Child.IsActive())
        {
            Areas.Add(MakeCapsule(Child, *Area, Space));
        }
    }
    return Areas;
}

TArray<FAreaCapsule> FAreas::GatherClear(MEntity Space)
{
    TArray<FAreaCapsule> Areas;
    if (!Space.IsValid() || Space.GetWorld() == nullptr)
    {
        return Areas;
    }
    const FTransform SpaceTransform = Space.ComputeWorldTransform();
    Space.GetWorld()->Each<FAreaComponent>([&Areas, &SpaceTransform](MEntity Entity, const FAreaComponent& Area)
    {
        if (Area.Use == EAreaUse::Clear && Entity.IsActive())
        {
            Areas.Add(MakeCapsule(Entity, Area, SpaceTransform));
        }
    });
    return Areas;
}

float FAreas::SignedDistance(const FAreaCapsule& Area, FVector2 Point)
{
    const FVector2 Along = Area.End - Area.Start;
    const float LengthSquared = Along.LengthSquared();
    const float Alpha = LengthSquared > FMath::SmallNumber
        ? FMath::Clamp(FVector2::DotProduct(Point - Area.Start, Along) / LengthSquared, 0.0f, 1.0f)
        : 0.0f;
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

bool FAreas::Reaches(const FAreaCapsule& Area, FVector2 Size)
{
    const float Reach = Area.Radius + Area.Falloff;
    const FVector2 Half = Size * 0.5f;
    return FMath::Min(Area.Start.X, Area.End.X) - Reach <= Half.X
        && FMath::Max(Area.Start.X, Area.End.X) + Reach >= -Half.X
        && FMath::Min(Area.Start.Y, Area.End.Y) - Reach <= Half.Y
        && FMath::Max(Area.Start.Y, Area.End.Y) + Reach >= -Half.Y;
}

TArray<FVector2> FAreas::GetOutline(const FAreaCapsule& Area, float Grow, float Spacing)
{
    // Half a circle around each end, turned away from the other end; the straight sides join them
    const float Radius = FMath::Max(Area.Radius + Grow, 0.0f);
    const FVector2 Along = Area.End - Area.Start;
    const float Length = Along.Length();
    const FVector2 Forward = Length > FMath::SmallNumber ? Along / Length : FVector2{1.0f, 0.0f};
    const FVector2 Side{-Forward.Y, Forward.X};
    const int32 Steps = FMath::Clamp(static_cast<int32>(FMath::Pi * Radius / FMath::Max(Spacing, 1.0f)) + 1, 4, 256);
    const int32 SideSteps = FMath::Max(static_cast<int32>(Length / FMath::Max(Spacing, 1.0f)), 1);
    TArray<FVector2> Points;
    for (const bool bEnd : {true, false})
    {
        const FVector2 Center = bEnd ? Area.End : Area.Start;
        const float Turn = bEnd ? -0.5f * FMath::Pi : 0.5f * FMath::Pi;
        for (int32 Step = 0; Step <= Steps; ++Step)
        {
            const float Angle = Turn + FMath::Pi * static_cast<float>(Step) / static_cast<float>(Steps);
            Points.Add(Center + (Forward * FMath::Cos(Angle) + Side * FMath::Sin(Angle)) * Radius);
        }

        // The straight side back to the other end, with no corner repeated
        const FVector2 From = Points.Last();
        const FVector2 To = From - Forward * (bEnd ? Length : -Length);
        for (int32 Step = 1; Step < SideSteps && Length > FMath::SmallNumber; ++Step)
        {
            Points.Add(From + (To - From) * (static_cast<float>(Step) / static_cast<float>(SideSteps)));
        }
    }
    return Points;
}

FAreaCapsule FAreas::MakeCapsule(MEntity Entity, const FAreaComponent& Area, const FTransform& Space)
{
    const FTransform Local = Entity.ComputeWorldTransform().GetRelativeTo(Space);
    const FVector End = Local.Location + Local.Rotation.RotateVector(FVector::Forward()) * Area.Length;
    return {.Start = {Local.Location.X, Local.Location.Y},
        .End = {End.X, End.Y},
        .Radius = Area.Radius,
        .Falloff = Area.Use == EAreaUse::Clear ? Area.Falloff : 0.0f};
}

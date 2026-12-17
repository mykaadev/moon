#include "Terrain/Library/FAreas.h"

#include "Components/Data/Components.h"
#include "Debug/MDebugCategories.h"
#include "Terrain/Components/TerrainComponents.h"
#include "World/MWorld.h"

void FAreas::RegisterCategory(MDebugCategories& Categories)
{
    Categories.Register(FDebugCategory(FName::FromRuntime(Category), "Areas", "Terrain", Color));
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
        if (Area != nullptr && Child.IsActive())
        {
            Areas.Add(MakeCapsule(Child, *Area, Space));
        }
    }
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

TArray<FVector2> FAreas::GetOutline(const FAreaCapsule& Area, float Spacing)
{
    // Half a circle around each end, turned away from the other end; the straight sides join them
    const float Radius = FMath::Max(Area.Radius, 0.0f);
    const FVector2 Along = Area.End - Area.Start;
    const float Length = Along.Length();
    const FVector2 Forward = Length > FMath::SmallNumber ? Along / Length : FVector2(1.0f, 0.0f);
    const FVector2 Side = FVector2(-Forward.Y, Forward.X);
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
    FAreaCapsule Capsule;
    Capsule.Start = FVector2(Local.Location.X, Local.Location.Y);
    Capsule.End = FVector2(End.X, End.Y);
    Capsule.Radius = Area.Radius;
    return Capsule;
}

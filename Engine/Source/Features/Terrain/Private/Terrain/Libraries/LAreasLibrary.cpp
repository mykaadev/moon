#include "Terrain/Libraries/LAreasLibrary.h"

#include "Terrain/Components/CAreaComponent.h"
#include "World/Debug/Registries/MDebugCategoryRegistry.h"
#include "World/Objects/MWorld.h"

void LAreasLibrary::RegisterCategory(MDebugCategoryRegistry& Categories)
{
    Categories.Register(FDebugCategory(FName::FromRuntime(Category), "Areas", "Terrain", Color));
}

TArray<FAreaCapsule> LAreasLibrary::GatherHoles(FEntity Terrain)
{
    TArray<FAreaCapsule> Areas;
    if (!Terrain.IsValid())
    {
        return Areas;
    }
    const FTransform Space = Terrain.ComputeWorldTransform();
    for (const FEntity Child : Terrain.GetChildren())
    {
        const CAreaComponent* const Area = Child.FindComponent<CAreaComponent>();
        if (Area != nullptr && Child.IsActive())
        {
            Areas.Add(MakeCapsule(Child, *Area, Space));
        }
    }
    return Areas;
}

float LAreasLibrary::SignedDistance(const FAreaCapsule& Area, FVector2 Point)
{
    const FVector2 Along = Area.End - Area.Start;
    const float LengthSquared = Along.LengthSquared();
    const float Alpha = LengthSquared > LMathLibrary::SmallNumber
        ? LMathLibrary::Clamp(FVector2::DotProduct(Point - Area.Start, Along) / LengthSquared, 0.0f, 1.0f)
        : 0.0f;
    return FVector2::Distance(Point, Area.Start + Along * Alpha) - Area.Radius;
}

TArray<FVector2> LAreasLibrary::GetOutline(const FAreaCapsule& Area, float Spacing)
{
    // Half a circle around each end, turned away from the other end; the straight sides join them
    const float Radius = LMathLibrary::Max(Area.Radius, 0.0f);
    const FVector2 Along = Area.End - Area.Start;
    const float Length = Along.Length();
    const FVector2 Forward = Length > LMathLibrary::SmallNumber ? Along / Length : FVector2(1.0f, 0.0f);
    const FVector2 Side = FVector2(-Forward.Y, Forward.X);
    const int32 Steps = LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Pi * Radius / LMathLibrary::Max(Spacing, 1.0f)) + 1, 4, 256);
    const int32 SideSteps = LMathLibrary::Max(static_cast<int32>(Length / LMathLibrary::Max(Spacing, 1.0f)), 1);
    TArray<FVector2> Points;
    for (const bool bEnd : {true, false})
    {
        const FVector2 Center = bEnd ? Area.End : Area.Start;
        const float Turn = bEnd ? -0.5f * LMathLibrary::Pi : 0.5f * LMathLibrary::Pi;
        for (int32 Step = 0; Step <= Steps; ++Step)
        {
            const float Angle = Turn + LMathLibrary::Pi * static_cast<float>(Step) / static_cast<float>(Steps);
            Points.Add(Center + (Forward * LMathLibrary::Cos(Angle) + Side * LMathLibrary::Sin(Angle)) * Radius);
        }

        // The straight side back to the other end, with no corner repeated
        const FVector2 From = Points.Last();
        const FVector2 To = From - Forward * (bEnd ? Length : -Length);
        for (int32 Step = 1; Step < SideSteps && Length > LMathLibrary::SmallNumber; ++Step)
        {
            Points.Add(From + (To - From) * (static_cast<float>(Step) / static_cast<float>(SideSteps)));
        }
    }
    return Points;
}

FAreaCapsule LAreasLibrary::MakeCapsule(FEntity Entity, const CAreaComponent& Area, const FTransform& Space)
{
    const FTransform Local = Entity.ComputeWorldTransform().GetRelativeTo(Space);
    const FVector End = Local.Location + Local.Rotation.RotateVector(FVector::Forward()) * Area.Length;
    FAreaCapsule Capsule;
    Capsule.Start = FVector2(Local.Location.X, Local.Location.Y);
    Capsule.End = FVector2(End.X, End.Y);
    Capsule.Radius = Area.Radius;
    return Capsule;
}

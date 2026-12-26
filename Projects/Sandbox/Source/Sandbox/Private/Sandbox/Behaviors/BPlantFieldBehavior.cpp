#include "Sandbox/Behaviors/BPlantFieldBehavior.h"

#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"
#include "ProceduralContent/Points/Libraries/LPointsLibrary.h"
#include "ProceduralContent/Points/Libraries/LScatterLibrary.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

void BPlantFieldBehavior::OnStart()
{
    const CTransformComponent* const Transform = GetEntity().FindComponent<CTransformComponent>();
    const FVector Origin = Transform != nullptr ? Transform->Local.Location : FVector();
    const FVector2 Middle(Origin.X, Origin.Y);
    const FVector2 Half(Size * 0.5f, Size * 0.5f);
    const uint64 Number = static_cast<uint64>(Seed);
    const FPointDensity Density = [this, Middle, Number](FVector2 Place)
    {
        // Plants thin out at the edge of a wood
        const float Wood = Cover * 2.0f - 1.0f - LNoiseLibrary::Sample(Woods, Number, Place);
        const bool bClear = (Place - Middle).LengthSquared() < Clearing * Clearing;
        return bClear ? 0.0f : LMathLibrary::Clamp(0.5f + Wood * 5.0f, 0.0f, 1.0f);
    };
    TArray<FProceduralPoint> Points = LScatterLibrary::JitteredGrid(Middle - Half, Middle + Half, Spacing, 0.8f, Number, Density);
    LPointsLibrary::Randomize(Points, Jitter);
    for (const FProceduralPoint& Point : Points)
    {
        FEntity Plant = GetWorld().CreateEntity("Plant");
        FTransform& Local = Plant.AddComponent<CTransformComponent>().Local;
        Local.Location = FVector(Point.Location.X, Point.Location.Y, Origin.Z);
        Local.Rotation = FRotator(0.0f, Point.Yaw, 0.0f).ToQuat();
        Local.Scale = FVector(Point.Scale, Point.Scale, Point.Scale);
        CStaticMeshComponent& Shown = Plant.AddComponent<CStaticMeshComponent>();
        Shown.Mesh = Mesh;
        Shown.Material = Material;
    }
}

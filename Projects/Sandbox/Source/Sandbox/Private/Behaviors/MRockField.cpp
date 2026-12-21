#include "Behaviors/MRockField.h"

#include "Behaviors/MRockMaker.h"
#include "Components/Data/Components.h"
#include "World/MWorld.h"

void MRockField::OnStart()
{
    const FAssetId Rock = GetWorld().AddSubsystem<MRockMaker>(ETickGroup::PrePhysics).GetRock(Side);

    // Rows ahead along X, centered across Y; each copy stands a little off its place, turned and larger or smaller
    const FTransformComponent* const Transform = GetEntity().FindComponent<FTransformComponent>();
    const FVector Origin = Transform != nullptr ? Transform->Local.Location : FVector();
    const int32 Across = FMath::Max(1, static_cast<int32>(FMath::Ceil(FMath::Sqrt(static_cast<float>(Count)))));
    const float Spacing = Size / static_cast<float>(Across);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const float Turn = static_cast<float>(Index) * 2.39996323f;
        const float Row = static_cast<float>(Index / Across) + 0.3f * FMath::Sin(Turn * 1.7f);
        const float Column = static_cast<float>(Index % Across) - static_cast<float>(Across) * 0.5f + 0.3f * FMath::Cos(Turn);
        MEntity Copy = GetWorld().CreateEntity("Rock");
        FTransform& Local = Copy.AddComponent<FTransformComponent>().Local;
        Local.Location = Origin + FVector(Row * Spacing, Column * Spacing, 0.0f);
        Local.Rotation = FQuat::FromAxisAngle(FVector::Up(), Turn);
        const float Larger = Scale * (1.0f + 0.35f * FMath::Sin(Turn * 3.1f));
        Local.Scale = FVector(Larger, Larger, Larger);
        Copy.AddComponent<FStaticMeshComponent>().Mesh = Rock;
    }
}

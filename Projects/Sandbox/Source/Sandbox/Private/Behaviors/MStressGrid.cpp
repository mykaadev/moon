#include "Behaviors/MStressGrid.h"

#include "Clips/Components/ClipComponents.h"
#include "Components/Data/Components.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "World/MWorld.h"

void MStressGrid::OnStart()
{
    const FTransformComponent* const Transform = GetEntity().FindComponent<FTransformComponent>();
    Origin = Transform ? Transform->Local.Location : FVector();
    Copies.Reserve(Count);
    int32 LightNumber = 0;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Copies.Add(PlaceCopy(Index));
        if (IsSpread(Index, Lights, Count))
        {
            PlaceLight(Index, LightNumber++);
        }
    }
}

void MStressGrid::OnFixedUpdate(float FixedDeltaTime)
{
    // Each moving copy bobs a meter up and down, out of step with its neighbors
    MovingSeconds += FixedDeltaTime;
    const int32 MovingCount = FMath::Min(Moving, Copies.Num());
    const int32 Stride = MovingCount > 0 ? Copies.Num() / MovingCount : 1;
    for (int32 Index = 0; Index < MovingCount; ++Index)
    {
        const float Height = 100.0f * FMath::Sin(MovingSeconds * 2.0f + static_cast<float>(Index));
        Copies[Index * Stride].EditComponent<FTransformComponent>().Local.Location.Z = Origin.Z + Height;
    }
    SwapMeshes();
    ChurnCopies();
}

int32 MStressGrid::NextCopy(int64& Cursor, int32 Count)
{
    // Stepping by a large prime visits the copies in an order that jumps across the grid
    const int32 Index = static_cast<int32>((Cursor * 7919) % FMath::Max(Count, 1));
    ++Cursor;
    return Index;
}

bool MStressGrid::IsSpread(int32 Index, int32 Chosen, int32 Total)
{
    // Index is chosen when the count of chosen copies before it grows across it
    const int64 Copies = FMath::Max(1, Total);
    return (static_cast<int64>(Index) * Chosen) / Copies != (static_cast<int64>(Index + 1) * Chosen) / Copies;
}

void MStressGrid::ChurnCopies()
{
    // Churned copies leave and come back as new entities, which take other slots in the renderer
    if (Copies.IsEmpty())
    {
        return;
    }
    for (int32 Churned = 0; Churned < Churn; ++Churned)
    {
        const int32 Index = NextCopy(ChurnCursor, Copies.Num());
        Copies[Index].Destroy();
        Copies[Index] = PlaceCopy(Index);
    }
}

void MStressGrid::SwapMeshes()
{
    // Each swapped copy moves on to the next of the grid's meshes
    const FAssetId Meshes[] = {Mesh, AlternateMesh, AccentMesh};
    if (Copies.IsEmpty())
    {
        return;
    }
    for (int32 Swapped = 0; Swapped < Swaps; ++Swapped)
    {
        FStaticMeshComponent& Shown = Copies[NextCopy(SwapCursor, Copies.Num())].EditComponent<FStaticMeshComponent>();
        for (int32 Step = 1; Step <= 3; ++Step)
        {
            const FAssetId Next = Meshes[(static_cast<int32>(SwapCursor) + Step) % 3];
            if (Next.IsValid() && Next != Shown.Mesh)
            {
                Shown.Mesh = Next;
                break;
            }
        }
    }
}

MEntity MStressGrid::PlaceCopy(int32 Index) const
{
    FAssetId CopyMesh = Mesh;
    if (IsSpread(Index, Accents, Count) && AccentMesh.IsValid())
    {
        CopyMesh = AccentMesh;
    }
    else if (Index % 2 == 1 && AlternateMesh.IsValid())
    {
        CopyMesh = AlternateMesh;
    }
    MEntity Copy = GetWorld().CreateEntity("Stress");
    Copy.AddComponent<FTransformComponent>().Local.Location = GetCopyLocation(Index);
    Copy.AddComponent<FStaticMeshComponent>().Mesh = CopyMesh;
    if (!Clip.IsEmpty())
    {
        FClipComponent& Player = Copy.AddComponent<FClipComponent>();
        Player.Clip = Clip;
        Player.Time = static_cast<float>(Index) * 0.618034f;
    }
    AddBody(Copy, Index);
    return Copy;
}

void MStressGrid::AddBody(MEntity Copy, int32 Index) const
{
    // The start direction turns by the golden angle from copy to copy, so neighbors part ways
    const float Angle = static_cast<float>(Index) * 2.39996323f;
    const FVector2 Direction(FMath::Cos(Angle), FMath::Sin(Angle));
    if (Bodies == EStressBodies::Body2D)
    {
        Copy.AddComponent<FBody2DComponent>().Velocity = Direction * BodySpeed;
        FCollider2DComponent Collider;
        Collider.Shape = ECollider2DShape::Box;
        Collider.Size = FVector2(BodySize, BodySize);
        Copy.AddComponent(Collider);
    }
    else if (Bodies == EStressBodies::Body3D)
    {
        Copy.AddComponent<FBody3DComponent>().Velocity = FVector(Direction.X, Direction.Y, 0.0f) * BodySpeed;
        Copy.AddComponent<FCollider3DComponent>().Shape = ECollider3DShape::Mesh;
    }
}

void MStressGrid::PlaceLight(int32 Index, int32 Number) const
{
    MEntity Light = GetWorld().CreateEntity("Stress Light");
    Light.AddComponent<FTransformComponent>().Local.Location = GetCopyLocation(Index) + FVector(0.0f, 0.0f, LightHeight);
    FPointLightComponent PointLight;
    PointLight.Intensity = LightIntensity;
    PointLight.Color = LightColors[Number % GetArrayCount(LightColors)];
    PointLight.Range = LightRange;
    Light.AddComponent(PointLight);
}

FVector MStressGrid::GetCopyLocation(int32 Index) const
{
    // A square grid of stacks: rows ahead along X, centered across Y, each stack Levels high
    const int32 Spots = (Count + Levels - 1) / Levels;
    const int32 Side = FMath::Max(1, static_cast<int32>(FMath::Ceil(FMath::Sqrt(static_cast<float>(Spots)))));
    const int32 Spot = Index / Levels;
    const float Spacing = Size / static_cast<float>(Side);
    const float Row = static_cast<float>(Spot / Side);
    const float Column = static_cast<float>(Spot % Side) - static_cast<float>(Side) * 0.5f;
    const float Level = static_cast<float>(Index % Levels);
    return Origin + FVector(Row * Spacing, Column * Spacing, Level * LevelHeight);
}

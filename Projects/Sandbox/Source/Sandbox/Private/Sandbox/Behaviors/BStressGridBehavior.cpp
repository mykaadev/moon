#include "Sandbox/Behaviors/BStressGridBehavior.h"

#include "Physics2D/Components/CBody2DComponent.h"
#include "Physics2D/Components/CCollider2DComponent.h"
#include "Physics3D/Components/CBody3DComponent.h"
#include "Physics3D/Components/CCollider3DComponent.h"
#include "World/Clips/Components/CClipComponent.h"
#include "World/Components/CPointLightComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"

void BStressGridBehavior::OnStart()
{
    const CTransformComponent* const Transform = GetEntity().FindComponent<CTransformComponent>();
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

void BStressGridBehavior::OnFixedUpdate(float FixedDeltaTime)
{
    // Each moving copy bobs a meter up and down, out of step with its neighbors
    MovingSeconds += FixedDeltaTime;
    const int32 MovingCount = LMathLibrary::Min(Moving, Copies.Num());
    const int32 Stride = MovingCount > 0 ? Copies.Num() / MovingCount : 1;
    for (int32 Index = 0; Index < MovingCount; ++Index)
    {
        const float Height = 100.0f * LMathLibrary::Sin(MovingSeconds * 2.0f + static_cast<float>(Index));
        Copies[Index * Stride].EditComponent<CTransformComponent>().Local.Location.Z = Origin.Z + Height;
    }
    SwapMeshes();
    ChurnCopies();
}

int32 BStressGridBehavior::NextCopy(int64& Cursor, int32 Count)
{
    // Stepping by a large prime visits the copies in an order that jumps across the grid
    const int32 Index = static_cast<int32>((Cursor * 7919) % LMathLibrary::Max(Count, 1));
    ++Cursor;
    return Index;
}

bool BStressGridBehavior::IsSpread(int32 Index, int32 Chosen, int32 Total)
{
    // Index is chosen when the count of chosen copies before it grows across it
    const int64 Copies = LMathLibrary::Max(1, Total);
    return (static_cast<int64>(Index) * Chosen) / Copies != (static_cast<int64>(Index + 1) * Chosen) / Copies;
}

void BStressGridBehavior::ChurnCopies()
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

void BStressGridBehavior::SwapMeshes()
{
    // Each swapped copy moves on to the next of the grid's meshes
    const FAssetId Meshes[] = {Mesh, AlternateMesh, AccentMesh};
    if (Copies.IsEmpty())
    {
        return;
    }
    for (int32 Swapped = 0; Swapped < Swaps; ++Swapped)
    {
        CStaticMeshComponent& Shown = Copies[NextCopy(SwapCursor, Copies.Num())].EditComponent<CStaticMeshComponent>();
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

FEntity BStressGridBehavior::PlaceCopy(int32 Index) const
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
    FEntity Copy = GetWorld().CreateEntity("Stress");
    Copy.AddComponent<CTransformComponent>().Local.Location = GetCopyLocation(Index);
    Copy.AddComponent<CStaticMeshComponent>().Mesh = CopyMesh;
    if (!Clip.IsEmpty())
    {
        CClipComponent& Player = Copy.AddComponent<CClipComponent>();
        Player.Clip = Clip;
        Player.Time = static_cast<float>(Index) * 0.618034f;
    }
    AddBody(Copy, Index);
    return Copy;
}

void BStressGridBehavior::AddBody(FEntity Copy, int32 Index) const
{
    // The start direction turns by the golden angle from copy to copy, so neighbors part ways
    const float Angle = static_cast<float>(Index) * 2.39996323f;
    const FVector2 Direction(LMathLibrary::Cos(Angle), LMathLibrary::Sin(Angle));
    if (Bodies == EStressBodies::Body2D)
    {
        Copy.AddComponent<CBody2DComponent>().Velocity = Direction * BodySpeed;
        CCollider2DComponent Collider;
        Collider.Shape = ECollider2DShape::Box;
        Collider.Size = FVector2(BodySize, BodySize);
        Copy.AddComponent(Collider);
    }
    else if (Bodies == EStressBodies::Body3D)
    {
        Copy.AddComponent<CBody3DComponent>().Velocity = FVector(Direction.X, Direction.Y, 0.0f) * BodySpeed;
        Copy.AddComponent<CCollider3DComponent>().Shape = ECollider3DShape::Mesh;
    }
}

void BStressGridBehavior::PlaceLight(int32 Index, int32 Number) const
{
    FEntity Light = GetWorld().CreateEntity("Stress Light");
    Light.AddComponent<CTransformComponent>().Local.Location = GetCopyLocation(Index) + FVector(0.0f, 0.0f, LightHeight);
    CPointLightComponent PointLight;
    PointLight.Intensity = LightIntensity;
    PointLight.Color = LightColors[Number % GetArrayCount(LightColors)];
    PointLight.Range = LightRange;
    Light.AddComponent(PointLight);
}

FVector BStressGridBehavior::GetCopyLocation(int32 Index) const
{
    // A square grid of stacks: rows ahead along X, centered across Y, each stack Levels high
    const int32 Spots = (Count + Levels - 1) / Levels;
    const int32 Side = LMathLibrary::Max(1, static_cast<int32>(LMathLibrary::Ceil(LMathLibrary::Sqrt(static_cast<float>(Spots)))));
    const int32 Spot = Index / Levels;
    const float Spacing = Size / static_cast<float>(Side);
    const float Row = static_cast<float>(Spot / Side);
    const float Column = static_cast<float>(Spot % Side) - static_cast<float>(Side) * 0.5f;
    const float Level = static_cast<float>(Index % Levels);
    return Origin + FVector(Row * Spacing, Column * Spacing, Level * LevelHeight);
}

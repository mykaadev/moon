#include "Behaviors/MStressGrid.h"

#include "Audio/MSoundPlayer.h"
#include "Components/Data/Components.h"
#include "Physics2D/Components/Physics2DComponents.h"
#include "Physics3D/Components/Physics3DComponents.h"
#include "World/MWorld.h"

void MStressGrid::OnStart()
{
    const FTransformComponent* const Transform = GetEntity().Find<FTransformComponent>();
    Origin = Transform ? Transform->Local.Location : FVector{};
    ChurnFramesLeft = ChurnFrames;
    Copies.Reserve(Count);
    int32 LightNumber = 0;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Copies.Add(PlaceCopy(Index));
        if (IsSpread(Index, Lights))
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
        Copies[Index * Stride].Edit<FTransformComponent>().Local.Location.Z = Origin.Z + Height;
    }
}

void MStressGrid::OnUpdate(float)
{
    SwapMeshes();
    PlaySounds();

    // Churned copies leave and come back as new entities, which take other slots in the renderer
    if (Churn <= 0 || ChurnFramesLeft <= 0 || Copies.IsEmpty())
    {
        return;
    }
    --ChurnFramesLeft;
    for (int32 Churned = 0; Churned < Churn; ++Churned)
    {
        const int32 Index = static_cast<int32>((ChurnCursor * 7919) % Copies.Num());
        ++ChurnCursor;
        Copies[Index].Destroy();
        Copies[Index] = PlaceCopy(Index);
    }
}

void MStressGrid::OnDisable()
{
    if (MSoundPlayer* const Sounds = GetWorld().GetSubsystem<MSoundPlayer>())
    {
        for (FSoundHandle& Handle : LoopHandles)
        {
            Sounds->SetLooping(Handle, LoopSound, false);
        }
    }
    LoopHandles.Clear();
}

float MStressGrid::GetTagFill(int32 Index) const
{
    return 0.5f + 0.5f * FMath::Sin(MovingSeconds * 1.5f + static_cast<float>(Index) * 0.7f);
}

void MStressGrid::SwapMeshes()
{
    // Each swapped copy moves on to the next of the grid's meshes, so the renderer finds a new mesh for it
    const FAssetId Meshes[] = {Mesh, AlternateMesh, AccentMesh};
    if (Swaps <= 0 || Copies.IsEmpty())
    {
        return;
    }
    for (int32 Swapped = 0; Swapped < Swaps; ++Swapped)
    {
        const int32 Index = static_cast<int32>((SwapCursor * 7919) % Copies.Num());
        ++SwapCursor;
        FStaticMeshComponent& Shown = Copies[Index].Edit<FStaticMeshComponent>();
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

void MStressGrid::PlaySounds()
{
    MSoundPlayer* const Sounds = GetWorld().GetSubsystem<MSoundPlayer>();
    if (Sounds == nullptr || Copies.IsEmpty())
    {
        return;
    }

    // The loops start once, on the first frame; the short sounds start at copies in turn, each at its copy's place
    if (LoopHandles.IsEmpty() && Loops > 0 && LoopSound.Sound.IsSet())
    {
        for (int32 Loop = 0; Loop < FMath::Min(Loops, Copies.Num()); ++Loop)
        {
            Sounds->SetLooping(LoopHandles.Emplace(), LoopSound, true);
        }
    }
    if (!ShotSound.Sound.IsSet())
    {
        return;
    }
    for (int32 Shot = 0; Shot < Shots; ++Shot)
    {
        const int32 Index = static_cast<int32>((ShotCursor * 7919) % Copies.Num());
        ++ShotCursor;
        const FVector Location = GetCopyLocation(Index);
        Sounds->Play(ShotSound, FVector2{Location.X, Location.Y});
    }
}

MEntity MStressGrid::PlaceCopy(int32 Index) const
{
    FAssetId CopyMesh = Mesh;
    if (IsSpread(Index, Accents) && AccentMesh.IsValid())
    {
        CopyMesh = AccentMesh;
    }
    else if (Index % 2 == 1 && AlternateMesh.IsValid())
    {
        CopyMesh = AlternateMesh;
    }
    MEntity Copy = GetWorld().CreateEntity("Stress");
    Copy.Add<FTransformComponent>().Local.Location = GetCopyLocation(Index);
    Copy.Add<FStaticMeshComponent>({.Mesh = CopyMesh});
    AddBody(Copy, Index);
    return Copy;
}

void MStressGrid::AddBody(MEntity Copy, int32 Index) const
{
    // The start direction turns by the golden angle from copy to copy, so neighbors part ways
    const float Angle = static_cast<float>(Index) * 2.39996323f;
    const FVector2 Direction{FMath::Cos(Angle), FMath::Sin(Angle)};
    if (Bodies == EStressBodies::Body2D)
    {
        Copy.Add<FBody2DComponent>({.Velocity = Direction * BodySpeed});
        Copy.Add<FCollider2DComponent>({.Shape = ECollider2DShape::Box, .Size = {BodySize, BodySize}});
    }
    else if (Bodies == EStressBodies::Body3D)
    {
        Copy.Add<FBody3DComponent>({.Velocity = FVector{Direction.X, Direction.Y, 0.0f} * BodySpeed});
        Copy.Add<FCollider3DComponent>({.Shape = ECollider3DShape::Mesh});
    }
}

void MStressGrid::PlaceLight(int32 Index, int32 Number) const
{
    MEntity Light = GetWorld().CreateEntity("Stress Light");
    Light.Add<FTransformComponent>().Local.Location = GetCopyLocation(Index) + FVector{0.0f, 0.0f, LightHeight};
    Light.Add<FPointLightComponent>({
        .Intensity = LightIntensity,
        .Color = LightColors[Number % LightColorCount],
        .Range = LightRange,
    });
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
    return Origin + FVector{Row * Spacing, Column * Spacing, Level * LevelHeight};
}

bool MStressGrid::IsSpread(int32 Index, int32 Chosen) const
{
    // Index is chosen when the count of chosen copies before it grows across it
    const int64 Total = FMath::Max(1, Count);
    return (int64{Index} * Chosen) / Total != (int64{Index + 1} * Chosen) / Total;
}

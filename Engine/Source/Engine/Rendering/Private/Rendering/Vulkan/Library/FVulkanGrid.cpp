#include "Rendering/Vulkan/Library/FVulkanGrid.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

// The side of the largest square GridPattern.slang draws, in centimeters
static constexpr double LargestSquare = 10000.0;

void FVulkanGrid::Draw(FVulkanScenePass& Pass)
{
    if (!Pass.Scene->Grid.IsSet())
    {
        return;
    }
    Pass.Frames->BeginZone(Pass.Commands, "GPU.Grid");
    const FVector2 Size = FVulkanSceneDraws::SetSceneViewport(Pass);
    const FGridConstants Constants = MakeConstants(Pass, Size);
    Pass.Pipelines->Bind(Pass.Commands, EScenePipeline::Grid);
    Pass.Pipelines->PushConstants(Pass.Commands, &Constants, sizeof(Constants));
    vkCmdDraw(Pass.Commands, 3, 1, 0, 0);
    Pass.Frames->CountDraws(1);
    Pass.Frames->EndZone(Pass.Commands);
}

FGridConstants FVulkanGrid::MakeConstants(const FVulkanScenePass& Pass, FVector2 Size)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FRenderGrid& Grid = Scene.Grid.GetValue();
    const FSceneView& View = Scene.View;
    const bool bPerspective = View.Projection == ECameraProjection::Perspective;
    const FVector2 Shown = View.GetShownSize(Size, 1.0f);
    const FVector LooksAlong = View.Rotation.RotateVector(FVector::Forward());
    const FVector Forward = ToPlane(Grid, LooksAlong);
    const FVector Right = ToPlane(Grid, View.Rotation.RotateVector(FVector::Right())) * (Shown.X * 0.5f);
    const FVector Up = ToPlane(Grid, View.Rotation.RotateVector(FVector::Up())) * (Shown.Y * 0.5f);

    // Counted in double precision, so the lines stay sharp and in place far from the origin
    const double FromX = GetDistance(Grid, View.Eye, Grid.AxisX);
    const double FromY = GetDistance(Grid, View.Eye, Grid.AxisY);
    const FVector2 Place{static_cast<float>(FromX - FMath::Floor(FromX / LargestSquare) * LargestSquare),
        static_cast<float>(FromY - FMath::Floor(FromY / LargestSquare) * LargestSquare)};
    const float Height = static_cast<float>(GetDistance(Grid, View.Eye, FVector::CrossProduct(Grid.AxisX, Grid.AxisY)));

    // With perspective, depth is this over the distance in front of the eye; a view without it faces its plane, which has one depth
    const float Ahead = bPerspective || Forward.Z == 0.0f ? 1.0f : -Height / Forward.Z;
    const TStaticArray<float, 4> Clip = Scene.ViewProjection.TransformPointToClip(LooksAlong * Ahead);
    return {
        .Forward = {Forward.X, Forward.Y, Forward.Z},
        .Height = Height,
        .Right = {Right.X, Right.Y, Right.Z},
        .Color = Grid.Color.GetPacked(),
        .Up = {Up.X, Up.Y, Up.Z},
        .ColorX = Grid.ColorX.GetPacked(),
        .Place = {Place.X, Place.Y},
        .FromOrigin = {static_cast<float>(FromX), static_cast<float>(FromY)},
        .ViewportPosition = {Scene.ViewportPosition.X, Scene.ViewportPosition.Y},
        .ViewportSize = {Size.X, Size.Y},
        .Depth = Clip[2] / Clip[3],
        .ColorY = Grid.ColorY.GetPacked(),
        .DepthTexture = Pass.Images->Depth->TextureIndex,
        .Orthographic = bPerspective ? 0u : 1u,
        .Least = FMath::Max(Grid.Scale, 1.0f),
    };
}

FVector FVulkanGrid::ToPlane(const FRenderGrid& Grid, const FVector& Vector)
{
    return {FVector::DotProduct(Vector, Grid.AxisX), FVector::DotProduct(Vector, Grid.AxisY),
        FVector::DotProduct(Vector, FVector::CrossProduct(Grid.AxisX, Grid.AxisY))};
}

double FVulkanGrid::GetDistance(const FRenderGrid& Grid, const FVector& Location, const FVector& Side)
{
    const FDoubleVector Way = FDoubleVector::From(Location) - Grid.Origin;
    return Way.X * static_cast<double>(Side.X) + Way.Y * static_cast<double>(Side.Y) + Way.Z * static_cast<double>(Side.Z);
}

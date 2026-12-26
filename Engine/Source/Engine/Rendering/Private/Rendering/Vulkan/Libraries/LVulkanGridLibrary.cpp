#include "Rendering/Vulkan/Libraries/LVulkanGridLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

// The side of the largest square GridPattern.slang draws, in centimeters
static constexpr double LargestSquare = 10000.0;

void LVulkanGridLibrary::Draw(FVulkanScenePass& Pass)
{
    if (!Pass.Scene->Grid.IsSet())
    {
        return;
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Grid");
    const FVector2 Size = LVulkanSceneDrawsLibrary::SetSceneViewport(Pass);
    LVulkanSceneDrawsLibrary::Draw(Pass, EScenePipeline::Grid, MakeConstants(Pass, Size));
}

FGridConstants LVulkanGridLibrary::MakeConstants(const FVulkanScenePass& Pass, FVector2 Size)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FRenderGrid& Grid = Scene.Grid.GetValue();
    const FSceneView& View = Scene.View;
    const bool bPerspective = View.IsPerspective();
    const FVector2 Shown = View.GetShownSize(Size, 1.0f);
    const FVector LooksAlong = View.GetForward();
    const FVector Forward = ToPlane(Grid, LooksAlong);
    const FVector Right = ToPlane(Grid, View.Rotation.RotateVector(FVector::Right())) * (Shown.X * 0.5f);
    const FVector Up = ToPlane(Grid, View.Rotation.RotateVector(FVector::Up())) * (Shown.Y * 0.5f);

    // Counted in double precision, so the lines stay sharp and in place far from the origin
    const double FromX = GetDistance(Grid, View.Eye, Grid.AxisX);
    const double FromY = GetDistance(Grid, View.Eye, Grid.AxisY);
    const FVector2 Place = FVector2(static_cast<float>(FromX - LMathLibrary::Floor(FromX / LargestSquare) * LargestSquare),
        static_cast<float>(FromY - LMathLibrary::Floor(FromY / LargestSquare) * LargestSquare));
    const float Height = static_cast<float>(GetDistance(Grid, View.Eye, FVector::CrossProduct(Grid.AxisX, Grid.AxisY)));

    // With perspective, depth is this over the distance in front of the eye
    const float Ahead = bPerspective || Forward.Z == 0.0f ? 1.0f : -Height / Forward.Z;
    const TStaticArray<float, 4> Clip = Scene.ViewProjection.TransformPointToClip(LooksAlong * Ahead);
    FGridConstants Constants;
    Constants.Forward = Forward;
    Constants.Height = Height;
    Constants.Right = Right;
    Constants.Color = Grid.Color;
    Constants.Up = Up;
    Constants.ColorX = Grid.ColorX;
    Constants.Place = Place;
    Constants.FromOrigin = FVector2(static_cast<float>(FromX), static_cast<float>(FromY));
    Constants.ViewportPosition = Scene.ViewportPosition;
    Constants.ViewportSize = Size;
    Constants.Depth = Clip[2] / Clip[3];
    Constants.ColorY = Grid.ColorY;
    Constants.DepthTexture = Pass.Images->Depth->TextureIndex;
    Constants.Orthographic = bPerspective ? 0u : 1u;
    Constants.Least = LMathLibrary::Max(Grid.Scale, 1.0f);
    Constants.ShiftX = Pass.GetShift().X;
    Constants.ShiftY = Pass.GetShift().Y;
    return Constants;
}

FVector LVulkanGridLibrary::ToPlane(const FRenderGrid& Grid, const FVector& Vector)
{
    return FVector(FVector::DotProduct(Vector, Grid.AxisX), FVector::DotProduct(Vector, Grid.AxisY),
        FVector::DotProduct(Vector, FVector::CrossProduct(Grid.AxisX, Grid.AxisY)));
}

double LVulkanGridLibrary::GetDistance(const FRenderGrid& Grid, const FVector& Location, const FVector& Side)
{
    const FDoubleVector Way = FDoubleVector::From(Location) - Grid.Origin;
    return Way.X * static_cast<double>(Side.X) + Way.Y * static_cast<double>(Side.Y) + Way.Z * static_cast<double>(Side.Z);
}

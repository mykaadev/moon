#include "Rendering/Vulkan/Library/FVulkanShapes.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

void FVulkanShapes::Upload(MVulkanDevice& Device, FVulkanViewState& State, int32 Slot, TArrayView<const FDrawShape> Shapes)
{
    State.ShapeCount[Slot] = Shapes.Num();
    State.TestedShapes[Slot] = 0;
    if (Shapes.IsEmpty())
    {
        return;
    }
    const uint64 Bytes = static_cast<uint64>(Shapes.Num()) * sizeof(FDrawShape);
    Device.ReserveBuffer(State.Shapes[Slot], Bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Shapes");
    State.TestedShapes[Slot] = Write(Shapes, static_cast<FDrawShape*>(State.Shapes[Slot]->Mapped));
    Device.FlushBuffer(*State.Shapes[Slot]);
}

uint32 FVulkanShapes::Write(TArrayView<const FDrawShape> Shapes, FDrawShape* Out)
{
    // Two passes keep each group in its order: the tested shapes, then those on top
    uint32 Tested = 0;
    for (const FDrawShape& Shape : Shapes)
    {
        if (Shape.OnTop == 0)
        {
            Out[Tested++] = Shape;
        }
    }
    uint32 Written = Tested;
    for (const FDrawShape& Shape : Shapes)
    {
        if (Shape.OnTop != 0)
        {
            Out[Written++] = Shape;
        }
    }
    return Tested;
}

void FVulkanShapes::Draw(const FVulkanScenePass& Pass, uint32 First, uint32 Count)
{
    if (Count == 0)
    {
        return;
    }
    const FDrawScene& Scene = *Pass.Scene;
    const FVulkanViewState& State = *Pass.State;
    const FVector2 Size{FMath::Max(Scene.ViewportSize.X, 1.0f), FMath::Max(Scene.ViewportSize.Y, 1.0f)};
    const VkViewport Viewport{Scene.ViewportPosition.X, Scene.ViewportPosition.Y, Size.X, Size.Y, 0.0f, 1.0f};
    const VkRect2D Scissor{{static_cast<int32>(FMath::Max(Scene.ViewportPosition.X, 0.0f)), static_cast<int32>(FMath::Max(Scene.ViewportPosition.Y, 0.0f))}, Pass.Size};
    vkCmdSetViewport(Pass.Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Pass.Commands, 0, 1, &Scissor);

    // Each shape is a quad the shader builds: six corners. The shader reads from the first shape asked for
    const FVector Right = Scene.View.Rotation.RotateVector(FVector::Right());
    const FVector Up = Scene.View.Rotation.RotateVector(FVector::Up());
    const FShapeConstants Constants{
        .ViewProjection = Scene.ViewProjection,
        .Right = {Right.X, Right.Y, Right.Z, 0.0f},
        .Up = {Up.X, Up.Y, Up.Z, 0.0f},
        .Shapes = State.Shapes[State.LastFrame % 2]->Address + static_cast<VkDeviceAddress>(First) * sizeof(FDrawShape),
        .ViewportPosition = {Scene.ViewportPosition.X, Scene.ViewportPosition.Y},
        .ViewportSize = {Size.X, Size.Y},
        .DepthTexture = Pass.Images->Depth->TextureIndex,
        .Orthographic = Scene.View.Projection == ECameraProjection::Perspective ? 0u : 1u,
    };
    Pass.Pipelines->Bind(Pass.Commands, EScenePipeline::Shapes);
    Pass.Pipelines->PushConstants(Pass.Commands, &Constants, sizeof(Constants));
    vkCmdDraw(Pass.Commands, 6, Count, 0, 0);
    Pass.Frames->CountDraws(1);
}

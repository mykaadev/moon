#include "Rendering/Vulkan/Libraries/LVulkanShapesLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

void LVulkanShapesLibrary::Upload(
    MVulkanDevice& Device, FVulkanViewSlot& InFlight, TArrayView<const FDrawShape> Shapes)
{
    InFlight.ShapeCount = Shapes.Num();
    InFlight.TestedShapes = 0;
    if (Shapes.IsEmpty())
    {
        return;
    }
    const uint64 Bytes = static_cast<uint64>(Shapes.Num()) * sizeof(FDrawShape);
    Device.ReserveBuffer(InFlight.Shapes, Bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Shapes");
    InFlight.TestedShapes = Write(Shapes, static_cast<FDrawShape*>(InFlight.Shapes->Mapped));
    Device.FlushBuffer(*InFlight.Shapes);
}

uint32 LVulkanShapesLibrary::Write(TArrayView<const FDrawShape> Shapes, FDrawShape* Out)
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

void LVulkanShapesLibrary::Draw(FVulkanScenePass& Pass, uint32 First, uint32 Count)
{
    if (Count == 0)
    {
        return;
    }
    const FDrawScene& Scene = *Pass.Scene;
    const FVector2 Size = LVulkanSceneDrawsLibrary::SetSceneViewport(Pass);

    // Each shape is a quad the shader builds from six corners
    FShapeConstants Constants;
    Constants.ViewProjection = Scene.ViewProjection;
    Constants.Right = Scene.View.Rotation.RotateVector(FVector::Right());
    Constants.Up = Scene.View.Rotation.RotateVector(FVector::Up());
    Constants.ShiftX = Pass.GetShift().X;
    Constants.ShiftY = Pass.GetShift().Y;
    Constants.Shapes = Pass.GetSlot().Shapes->Address + static_cast<VkDeviceAddress>(First) * sizeof(FDrawShape);
    Constants.ViewportPosition = Scene.ViewportPosition;
    Constants.ViewportSize = Size;
    Constants.DepthTexture = Pass.Images->Depth->TextureIndex;
    Constants.Orthographic = Scene.View.IsPerspective() ? 0u : 1u;
    LVulkanSceneDrawsLibrary::Draw(Pass, EScenePipeline::Shapes, Constants, 6, Count);
}

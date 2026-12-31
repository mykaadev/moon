#include "Rendering/Vulkan/Libraries/LVulkanShapesLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>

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
    Bind(Pass, Pass.GetSlot().Shapes->Address + static_cast<VkDeviceAddress>(First) * sizeof(FDrawShape));
    vkCmdDraw(Pass.Commands, 6, Count, 0, 0);
    Pass.Frames->CountDraws(1);
}

VkDeviceAddress LVulkanShapesLibrary::OpenShaderShapes(FVulkanScenePass& Pass)
{
    FVulkanViewSlot& Slot = Pass.GetSlot();
    if (Slot.bShaderShapes)
    {
        return Slot.ShaderShapes->Address;
    }
    Slot.bShaderShapes = true;
    TUniquePtr<FVulkanBuffer>& List = Pass.State->ShaderShapes;
    Pass.Device->ReserveBuffer(List, static_cast<uint64>(MostShaderShapes) * sizeof(FDrawShape), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT,
        false, "Shapes from shaders", 1.0f);
    Pass.Device->ReserveBuffer(Slot.ShaderShapes, sizeof(FShaderShapes),
        VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, true, "Draw of shapes from shaders");
    FShaderShapes Empty;
    Empty.Shapes = List->Address;
    Empty.Most = MostShaderShapes;
    std::memcpy(Slot.ShaderShapes->Mapped, &Empty, sizeof(Empty));
    Pass.Device->FlushBuffer(*Slot.ShaderShapes);
    const FGpuAccess Written[] = {
        FGpuAccess(*List, EGpuUse::ShaderWrite), FGpuAccess(*Slot.ShaderShapes, EGpuUse::ShaderWrite)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Written);
    return Slot.ShaderShapes->Address;
}

void LVulkanShapesLibrary::CloseShaderShapes(FVulkanScenePass& Pass)
{
    FVulkanViewSlot& Slot = Pass.GetSlot();
    if (!Slot.bShaderShapes)
    {
        return;
    }
    const FGpuAccess Read[] = {FGpuAccess(*Pass.State->ShaderShapes, EGpuUse::ShaderRead),
        FGpuAccess(*Slot.ShaderShapes, EGpuUse::IndirectRead)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Read);
}

void LVulkanShapesLibrary::DrawShaderShapes(FVulkanScenePass& Pass)
{
    const FVulkanViewSlot& Slot = Pass.GetSlot();
    if (!Slot.bShaderShapes)
    {
        return;
    }
    Bind(Pass, Pass.State->ShaderShapes->Address);
    vkCmdDrawIndirect(Pass.Commands, Slot.ShaderShapes->Buffer, 0, 1, sizeof(FShaderShapes));
    Pass.Frames->CountDraws(1);
}

void LVulkanShapesLibrary::Bind(FVulkanScenePass& Pass, VkDeviceAddress Shapes)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FVector2 Size = LVulkanSceneDrawsLibrary::SetSceneViewport(Pass);

    // Each shape is a quad the shader builds from six corners
    FShapeConstants Constants;
    Constants.ViewProjection = Scene.ViewProjection;
    Constants.Right = Scene.View.Rotation.RotateVector(FVector::Right());
    Constants.Up = Scene.View.Rotation.RotateVector(FVector::Up());
    Constants.ShiftX = Pass.GetShift().X;
    Constants.ShiftY = Pass.GetShift().Y;
    Constants.Shapes = Shapes;
    Constants.ViewportPosition = Scene.ViewportPosition;
    Constants.ViewportSize = Size;
    Constants.DepthTexture = Pass.Images->Depth->TextureIndex;
    Constants.Orthographic = Scene.View.IsPerspective() ? 0u : 1u;
    Pass.Bind(EScenePipeline::Shapes);
    Pass.Pipelines->PushConstants(Pass.Commands, Constants);
}

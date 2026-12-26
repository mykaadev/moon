#include "Rendering/Vulkan/Libraries/LVulkanOutlineLibrary.h"

#include "Core/Containers/Types/TSet.h"
#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

void LVulkanOutlineLibrary::RecordMask(FVulkanScenePass& Pass, const MInstanceScene& Instances)
{
    const FRenderOutline& Outline = Pass.Scene->Outline;
    if (Outline.IsEmpty())
    {
        return;
    }
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanSceneImages& Images = *Pass.Images;
    const MGpuZone Zone(*Pass.Frames, Commands, "GPU.Outline.Mask");
    if (!Images.OutlineMask.IsValid())
    {
        Images.OutlineMask =
            Pass.Device->MakeTarget(Pass.Size, MVulkanScenePipelines::OutlineMaskFormat, "Outline mask");
    }

    // The mask starts empty; each mesh then marks the pixels it covers
    FVulkanImage& Mask = *Images.OutlineMask;
    const FGpuAccess Drawn[] = {
        FGpuAccess(Mask, EGpuUse::ColorTarget), FGpuAccess(*Images.Depth, EGpuUse::ShaderRead)};
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, Drawn);
    LVulkanPipelinesLibrary::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Pass.Size), Mask.View, VK_NULL_HANDLE,
        VK_ATTACHMENT_LOAD_OP_CLEAR);
    LVulkanPipelinesLibrary::SetFullViewport(Commands, Pass.Size);
    Pass.Bind(EScenePipeline::OutlineMask);
    const TArray<int32> Selected = FindSections(Instances, Outline.Selected);
    const TArray<int32> Hovered = FindSections(Instances, Outline.Hovered);
    DrawSections(Pass, Instances, Selected, 0);
    DrawSections(Pass, Instances, Hovered, 1);
    vkCmdEndRendering(Commands);
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, FGpuAccess(Mask, EGpuUse::ShaderRead));
}

void LVulkanOutlineLibrary::Draw(FVulkanScenePass& Pass)
{
    if (!IsDrawn(Pass))
    {
        return;
    }
    const FRenderOutline& Outline = Pass.Scene->Outline;
    const FVulkanImage& Mask = *Pass.Images->OutlineMask;
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Outline");
    LVulkanSceneDrawsLibrary::SetSceneViewport(Pass);
    FOutlineConstants Constants;
    Constants.Color = FLinearColor(Outline.Color.R / 255.0f, Outline.Color.G / 255.0f, Outline.Color.B / 255.0f,
        Outline.Color.A / 255.0f);
    Constants.Texel =
        FVector2(1.0f / static_cast<float>(Mask.Extent.width), 1.0f / static_cast<float>(Mask.Extent.height));
    Constants.Mask = Mask.TextureIndex;
    Constants.Scale = LMathLibrary::Max(Outline.Scale, 0.5f);
    LVulkanSceneDrawsLibrary::Draw(Pass, EScenePipeline::Outline, Constants);
}

bool LVulkanOutlineLibrary::IsDrawn(const FVulkanScenePass& Pass)
{
    return !Pass.Scene->Outline.IsEmpty() && Pass.Images->OutlineMask.IsValid();
}

TArray<int32> LVulkanOutlineLibrary::FindSections(const MInstanceScene& Instances, TArrayView<const uint32> Ids)
{
    TArray<int32> Found;
    if (Ids.IsEmpty())
    {
        return Found;
    }
    TSet<uint32> Wanted;
    for (const uint32 Id : Ids)
    {
        Wanted.Add(Id);
    }

    const TArrayView<const MInstanceScene::FPrimitive> Primitives = Instances.GetPrimitives();
    const TArrayView<const MInstanceScene::FSection> Sections = Instances.GetSections();
    for (int32 Index = 0; Index < Sections.Num(); ++Index)
    {
        const MInstanceScene::FSection& Section = Sections[Index];
        if (Section.Primitive != MInstanceScene::FreeRecord
            && Wanted.Contains(Primitives[static_cast<int32>(Section.Primitive)].Id))
        {
            Found.Add(Index);
        }
    }
    return Found;
}

void LVulkanOutlineLibrary::DrawSections(
    FVulkanScenePass& Pass, const MInstanceScene& Instances, TArrayView<const int32> Sections, uint32 Group)
{
    if (Sections.IsEmpty())
    {
        return;
    }
    const FDrawScene& Scene = *Pass.Scene;
    const VkCommandBuffer Commands = Pass.Commands;
    FOutlineMaskConstants Constants;
    Constants.ViewProjection = Scene.ViewProjection;
    Constants.Eye = Scene.View.Eye;
    Constants.Group = Group;
    Constants.Primitives = Pass.Gpu->Primitives->Address;
    Constants.Sections = Pass.Gpu->Sections->Address;
    Constants.Wind = Pass.Wind;
    Constants.DepthTexture = Pass.Images->Depth->TextureIndex;
    Constants.Orthographic = Scene.View.IsPerspective() ? 0u : 1u;
    Constants.Shift = Pass.GetShift();
    Pass.Pipelines->PushConstants(Commands, Constants);

    // One draw per section; the mesh pages are bound again only when they change
    const TArrayView<const MInstanceScene::FSection> Records = Instances.GetSections();
    const TArrayView<const MInstanceScene::FBatch> Batches = Instances.GetBatches();
    int32 BoundPage = IndexNone;
    int32 BoundIndexPage = IndexNone;
    for (const int32 Index : Sections)
    {
        const MInstanceScene::FMeshSection& Run = Batches[static_cast<int32>(Records[Index].Batch)].Run;
        if (Run.Page != BoundPage)
        {
            BoundPage = Run.Page;
            const FMeshPage& Page = Pass.Meshes->GetMeshPage(Run.Page);
            const VkDeviceSize Offset = 0;
            vkCmdBindVertexBuffers(Commands, 0, 1, &Page.Positions->Buffer, &Offset);
        }
        if (Run.IndexPage != BoundIndexPage)
        {
            BoundIndexPage = Run.IndexPage;
            const FMeshPage& Page = Pass.Meshes->GetMeshPage(Run.IndexPage);
            vkCmdBindIndexBuffer(Commands, Page.Indices->Buffer, 0, VK_INDEX_TYPE_UINT32);
        }
        vkCmdDrawIndexed(Commands, Run.IndexCount, 1, Run.FirstIndex, Run.VertexOffset, static_cast<uint32>(Index));
    }
    Pass.Frames->CountDraws(Sections.Num());
}

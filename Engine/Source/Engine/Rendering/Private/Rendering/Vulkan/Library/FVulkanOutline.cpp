#include "Rendering/Vulkan/Library/FVulkanOutline.h"

#include "Containers/TSet.h"
#include "Rendering/Data/FDrawList.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanPipelines.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

void FVulkanOutline::RecordMask(FVulkanScenePass& Pass, const MInstanceScene& Instances)
{
    const FRenderOutline& Outline = Pass.Scene->Outline;
    if (Outline.IsEmpty())
    {
        return;
    }
    const VkCommandBuffer Commands = Pass.Commands;
    FVulkanSceneImages& Images = *Pass.Images;
    Pass.Frames->BeginZone(Commands, "GPU.Outline.Mask");
    if (!Images.OutlineMask.IsValid())
    {
        TResult<TUniquePtr<FVulkanImage>> Made = Pass.Device->CreateImage(Pass.Size.width, Pass.Size.height,
            MVulkanScenePipelines::OutlineMaskFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT,
            "Outline mask");
        ENGINE_CHECKF(Made.IsOk(), "{}", Made.GetError().Message);
        Images.OutlineMask = Made.StealValue();
        Pass.Device->AddTexture(*Images.OutlineMask);
    }

    // The mask starts empty; each mesh then marks the pixels it covers, compared with the scene's finished depth
    FVulkanImage& Mask = *Images.OutlineMask;
    const FGpuAccess Drawn[] = {
        {.Image = &Mask, .Use = EGpuUse::ColorTarget}, {.Image = Images.Depth.Get(), .Use = EGpuUse::ShaderRead}};
    FVulkanBarriers::Use(Commands, Pass.Frame, Drawn);
    FVulkanPipelines::BeginRendering(Commands, {{0, 0}, Pass.Size}, Mask.View, VK_NULL_HANDLE,
        VK_ATTACHMENT_LOAD_OP_CLEAR);
    const VkViewport Viewport{
        0.0f, 0.0f, static_cast<float>(Pass.Size.width), static_cast<float>(Pass.Size.height), 0.0f, 1.0f};
    const VkRect2D Scissor{{0, 0}, Pass.Size};
    vkCmdSetViewport(Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Commands, 0, 1, &Scissor);
    Pass.Pipelines->Bind(Commands, EScenePipeline::OutlineMask);
    const TArray<int32> Selected = FindSections(Instances, Outline.Selected);
    const TArray<int32> Hovered = FindSections(Instances, Outline.Hovered);
    DrawSections(Pass, Instances, Selected, 0);
    DrawSections(Pass, Instances, Hovered, 1);
    vkCmdEndRendering(Commands);
    const FGpuAccess Read[] = {{.Image = &Mask, .Use = EGpuUse::ShaderRead}};
    FVulkanBarriers::Use(Commands, Pass.Frame, Read);
    Pass.Frames->EndZone(Commands);
}

void FVulkanOutline::Draw(FVulkanScenePass& Pass)
{
    if (!IsDrawn(Pass))
    {
        return;
    }
    const FRenderOutline& Outline = Pass.Scene->Outline;
    const FVulkanImage& Mask = *Pass.Images->OutlineMask;
    Pass.Frames->BeginZone(Pass.Commands, "GPU.Outline");
    FVulkanSceneDraws::SetSceneViewport(Pass);
    const FOutlineConstants Constants{
        .Color = {Outline.Color.R / 255.0f, Outline.Color.G / 255.0f, Outline.Color.B / 255.0f,
            Outline.Color.A / 255.0f},
        .Texel = {1.0f / static_cast<float>(Mask.Extent.width), 1.0f / static_cast<float>(Mask.Extent.height)},
        .Mask = Mask.TextureIndex,
        .Scale = FMath::Max(Outline.Scale, 0.5f),
    };
    Pass.Pipelines->Bind(Pass.Commands, EScenePipeline::Outline);
    Pass.Pipelines->PushConstants(Pass.Commands, &Constants, sizeof(Constants));
    vkCmdDraw(Pass.Commands, 3, 1, 0, 0);
    Pass.Frames->CountDraws(1);
    Pass.Frames->EndZone(Pass.Commands);
}

bool FVulkanOutline::IsDrawn(const FVulkanScenePass& Pass)
{
    return !Pass.Scene->Outline.IsEmpty() && Pass.Images->OutlineMask.IsValid();
}

TArray<int32> FVulkanOutline::FindSections(const MInstanceScene& Instances, TArrayView<const uint32> Ids)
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

    // Only the full mesh: its simpler levels cover the same shape
    const TArrayView<const MInstanceScene::FPrimitive> Primitives = Instances.GetPrimitives();
    const TArrayView<const MInstanceScene::FSection> Sections = Instances.GetSections();
    for (int32 Index = 0; Index < Sections.Num(); ++Index)
    {
        const MInstanceScene::FSection& Section = Sections[Index];
        if (Section.Primitive != MInstanceScene::FreeRecord && (Section.Lod & 0xFFu) == 0
            && Wanted.Contains(Primitives[static_cast<int32>(Section.Primitive)].Id))
        {
            Found.Add(Index);
        }
    }
    return Found;
}

void FVulkanOutline::DrawSections(
    FVulkanScenePass& Pass, const MInstanceScene& Instances, TArrayView<const int32> Sections, uint32 Group)
{
    if (Sections.IsEmpty())
    {
        return;
    }
    const FDrawScene& Scene = *Pass.Scene;
    const VkCommandBuffer Commands = Pass.Commands;
    const FOutlineMaskConstants Constants{
        .ViewProjection = Scene.ViewProjection,
        .Eye = Scene.View.Eye,
        .Group = Group,
        .Primitives = Pass.Gpu->Primitives->Address,
        .Sections = Pass.Gpu->Sections->Address,
        .Size = {static_cast<float>(Pass.Size.width), static_cast<float>(Pass.Size.height)},
        .DepthTexture = Pass.Images->Depth->TextureIndex,
        .Orthographic = Scene.View.Projection == ECameraProjection::Perspective ? 0u : 1u,
    };
    Pass.Pipelines->PushConstants(Commands, &Constants, sizeof(Constants));

    // One draw per section, its number as the first instance; the mesh page is bound again only when it changes
    const TArrayView<const MInstanceScene::FSection> Records = Instances.GetSections();
    const TArrayView<const MInstanceScene::FBatch> Batches = Instances.GetBatches();
    int32 BoundPage = IndexNone;
    for (const int32 Index : Sections)
    {
        const MInstanceScene::FMeshSection& Run = Batches[static_cast<int32>(Records[Index].Batch)].Run;
        if (Run.Page != BoundPage)
        {
            BoundPage = Run.Page;
            const FMeshPage& Page = Pass.Meshes->GetMeshPage(Run.Page);
            const VkDeviceSize Offset = 0;
            vkCmdBindVertexBuffers(Commands, 0, 1, &Page.Positions->Buffer, &Offset);
            vkCmdBindIndexBuffer(Commands, Page.Indices->Buffer, 0, VK_INDEX_TYPE_UINT32);
        }
        vkCmdDrawIndexed(Commands, Run.IndexCount, 1, Run.FirstIndex, Run.VertexOffset, static_cast<uint32>(Index));
    }
    Pass.Frames->CountDraws(Sections.Num());
}

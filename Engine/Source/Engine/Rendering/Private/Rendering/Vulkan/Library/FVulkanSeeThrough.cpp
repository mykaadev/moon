#include "Rendering/Vulkan/Library/FVulkanSeeThrough.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanAntiAliasing.h"
#include "Rendering/Vulkan/Library/FVulkanFog.h"
#include "Rendering/Vulkan/Library/FVulkanMeshPass.h"
#include "Rendering/Vulkan/Library/FVulkanPipelines.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/Library/FVulkanSky.h"
#include "Rendering/Vulkan/MGpuZone.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

void FVulkanSeeThrough::Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances)
{
    // The debug views show them as they show everything else
    if (FVulkanMeshPass::GetPipeline(Pass.Scene->View.ViewMode) != EScenePipeline::Mesh)
    {
        return;
    }
    for (const MInstanceScene::FBatch& Batch : Instances.GetBatches())
    {
        Pass.bWater = Pass.bWater || (Batch.Count > 0 && (Batch.Run.State & MInstanceScene::StateWater) != 0);
        Pass.bGlass = Pass.bGlass || (Batch.Count > 0 && (Batch.Run.State & MInstanceScene::StateGlass) != 0);
    }
    if (!Pass.bWater && !Pass.bGlass)
    {
        return;
    }
    FVulkanSceneImages& Images = *Pass.Images;
    if (!Images.BehindLight.IsValid())
    {
        static constexpr VkImageUsageFlags Copied = VK_IMAGE_USAGE_TRANSFER_DST_BIT;
        Images.BehindLight = Pass.Device->MakeTarget(Pass.Size, MVulkanScenePipelines::LightFormat, "Light behind", Copied);
        Images.BehindDepth = Pass.Device->MakeTarget(Pass.Size, MVulkanScenePipelines::DepthFormat, "Depth behind", Copied);
    }
    if (FVulkanSky::IsLit(*Pass.Scene))
    {
        FVulkanSky::ReserveTables(*Pass.Device, *Pass.State);
    }
}

void FVulkanSeeThrough::WriteConstants(const FVulkanScenePass& Pass, FSceneConstants& Constants)
{
    if (!Pass.bWater && !Pass.bGlass)
    {
        return;
    }
    const FSceneView& View = Pass.Scene->View;
    Constants.BehindLight = Pass.Images->BehindLight->TextureIndex;
    Constants.BehindDepth = Pass.Images->BehindDepth->TextureIndex;
    Constants.NearClip = FMath::Max(View.NearClip, 0.01f);
    Constants.Time = View.Time;
    if (FVulkanSky::IsLit(*Pass.Scene))
    {
        Constants.SkyView = Pass.State->SkyView->TextureIndex;
        Constants.SkyHeight = FVulkanSky::GetHeight(View.Sky.GetValue());
        Constants.SkyRadius = View.Sky.GetValue().PlanetRadius;
    }
    if (FVulkanFog::IsDrawn(*Pass.Scene))
    {
        const FFogConstants Fog = FVulkanFog::GetConstants(Pass);
        Constants.FogAbove = Fog.FogAbove;
        Constants.FogColor = Fog.FogColor;
        Constants.FogLoss = Fog.FogLoss;
        Constants.FogHeight = Fog.FogHeight;
    }
}

void FVulkanSeeThrough::RecordWater(FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    if (!Pass.bWater && !Pass.bGlass)
    {
        return;
    }
    CopyBehind(Pass);
    if (Pass.bWater)
    {
        const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Water");
        Record(Pass, Cull, Pass.State->bSmoothed ? EScenePipeline::MovingWater : EScenePipeline::Water);
    }
}

void FVulkanSeeThrough::RecordGlass(FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    if (Pass.bGlass)
    {
        const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Glass");
        Record(Pass, Cull, EScenePipeline::Glass);
    }
}

void FVulkanSeeThrough::CopyBehind(FVulkanScenePass& Pass)
{
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.CopyBehind");
    const FVulkanSceneImages& Images = *Pass.Images;
    const FGpuAccess Copied[] = {
        FGpuAccess(*Images.Light, EGpuUse::TransferRead),
        FGpuAccess(*Images.Depth, EGpuUse::TransferRead),
        FGpuAccess(*Images.BehindLight, EGpuUse::TransferWrite),
        FGpuAccess(*Images.BehindDepth, EGpuUse::TransferWrite),
    };
    FVulkanBarriers::Use(Pass.Commands, Pass.Frame, Copied);
    VkImageCopy Region = VkImageCopy();
    Region.srcSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1);
    Region.dstSubresource = Region.srcSubresource;
    Region.extent = VkExtent3D(Pass.Size.width, Pass.Size.height, 1);
    vkCmdCopyImage(Pass.Commands, Images.Light->Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, Images.BehindLight->Image,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region);
    Region.srcSubresource.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    Region.dstSubresource.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT;
    vkCmdCopyImage(Pass.Commands, Images.Depth->Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, Images.BehindDepth->Image,
        VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region);
}

void FVulkanSeeThrough::Record(FVulkanScenePass& Pass, const FCullConstants& Cull, EScenePipeline Pipeline)
{
    const VkCommandBuffer Commands = Pass.Commands;
    const FVulkanSceneImages& Images = *Pass.Images;
    FGpuAccess Accesses[16] = {
        FGpuAccess(*Images.Light, EGpuUse::ColorTarget),
        FGpuAccess(*Images.Depth, EGpuUse::DepthTarget),
        FGpuAccess(*Images.BehindLight, EGpuUse::ShaderRead),
        FGpuAccess(*Images.BehindDepth, EGpuUse::ShaderRead),
        FGpuAccess(*Pass.State->Exposure, EGpuUse::ShaderRead),
    };
    int32 Count = 5;
    FVulkanMeshPass::AddDrawAccesses(Pass, Accesses, Count);
    const bool bMoving = Pipeline == EScenePipeline::MovingWater;
    if (bMoving)
    {
        FVulkanAntiAliasing::AddAccesses(Pass, Accesses, Count);
    }
    FVulkanBarriers::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Accesses, Count));
    FVulkanPipelines::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Pass.Size), Images.Light->View,
        Images.Depth->View, VK_ATTACHMENT_LOAD_OP_LOAD, VkClearColorValue(),
        bMoving ? Images.Velocity->View : VK_NULL_HANDLE);
    FVulkanPipelines::SetFullViewport(Commands, Pass.Size);
    const FMeshConstants Constants = FVulkanMeshPass::MakeConstants(Pass, Cull);
    Pass.Pipelines->PushConstants(Commands, Constants);
    FVulkanSceneDraws::DrawBatches(Pass, 0, Pipeline);
    if (Pass.bTwoPasses)
    {
        FVulkanSceneDraws::DrawBatches(Pass, Pass.SecondView * Pass.Batches.Num(), Pipeline);
    }
    vkCmdEndRendering(Commands);
}

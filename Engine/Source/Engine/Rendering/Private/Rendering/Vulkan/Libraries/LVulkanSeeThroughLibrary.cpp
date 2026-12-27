#include "Rendering/Vulkan/Libraries/LVulkanSeeThroughLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanAntiAliasingLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanFogLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanMeshPassLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanParticlesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSkyLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

void LVulkanSeeThroughLibrary::Plan(FVulkanScenePass& Pass, const MInstanceScene& Instances)
{
    // The debug views show them as they show everything else
    if (LVulkanMeshPassLibrary::GetPipeline(Pass.Scene->View.ViewMode) != EScenePipeline::Mesh)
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
    if (LVulkanSkyLibrary::IsLit(*Pass.Scene))
    {
        LVulkanSkyLibrary::ReserveTables(*Pass.Device, *Pass.State);
    }
}

void LVulkanSeeThroughLibrary::WriteConstants(const FVulkanScenePass& Pass, FSceneConstants& Constants)
{
    const FSceneView& View = Pass.Scene->View;
    const bool bSurfaces = Pass.bWater || Pass.bGlass;
    if (bSurfaces)
    {
        Constants.BehindLight = Pass.Images->BehindLight->TextureIndex;
        Constants.BehindDepth = Pass.Images->BehindDepth->TextureIndex;
        Constants.NearClip = LMathLibrary::Max(View.NearClip, 0.01f);
        Constants.Time = View.Time;
    }
    if (bSurfaces && LVulkanSkyLibrary::IsLit(*Pass.Scene))
    {
        Constants.SkyView = Pass.State->SkyView->TextureIndex;
        Constants.SkyHeight = LVulkanSkyLibrary::GetHeight(View.Sky.GetValue());
        Constants.SkyRadius = View.Sky.GetValue().PlanetRadius;
    }

    // The fog is drawn before them, so they work out what of it lies in front of them. The tables of the sky may not be there yet
    if ((bSurfaces || LVulkanParticlesLibrary::IsDrawn(*Pass.Scene)) && LVulkanFogLibrary::IsDrawn(*Pass.Scene))
    {
        const FFogConstants Fog = LVulkanFogLibrary::GetFogAlone(View.Fog.GetValue());
        Constants.FogAbove = Fog.FogAbove;
        Constants.FogColor = Fog.FogColor;
        Constants.FogLoss = Fog.FogLoss;
        Constants.FogHeight = Fog.FogHeight;
    }
}

void LVulkanSeeThroughLibrary::RecordWater(FVulkanScenePass& Pass, const FCullConstants& Cull)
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

void LVulkanSeeThroughLibrary::RecordGlass(FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    if (Pass.bGlass)
    {
        const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Glass");
        Record(Pass, Cull, EScenePipeline::Glass);
    }
}

void LVulkanSeeThroughLibrary::CopyBehind(FVulkanScenePass& Pass)
{
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.CopyBehind");
    const FVulkanSceneImages& Images = *Pass.Images;
    const FGpuAccess Copied[] = {
        FGpuAccess(*Images.Light, EGpuUse::TransferRead),
        FGpuAccess(*Images.Depth, EGpuUse::TransferRead),
        FGpuAccess(*Images.BehindLight, EGpuUse::TransferWrite),
        FGpuAccess(*Images.BehindDepth, EGpuUse::TransferWrite),
    };
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Copied);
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

void LVulkanSeeThroughLibrary::Record(FVulkanScenePass& Pass, const FCullConstants& Cull, EScenePipeline Pipeline)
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
    LVulkanMeshPassLibrary::AddDrawAccesses(Pass, Accesses, Count);
    const bool bMoving = Pipeline == EScenePipeline::MovingWater;
    if (bMoving)
    {
        LVulkanAntiAliasingLibrary::AddAccesses(Pass, Accesses, Count);
    }
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Accesses, Count));
    LVulkanPipelinesLibrary::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Pass.Size), Images.Light->View,
        Images.Depth->View, VK_ATTACHMENT_LOAD_OP_LOAD, VkClearColorValue(),
        bMoving ? Images.Velocity->View : VK_NULL_HANDLE);
    LVulkanPipelinesLibrary::SetFullViewport(Commands, Pass.Size);
    const FMeshConstants Constants = LVulkanMeshPassLibrary::MakeConstants(Pass, Cull);
    Pass.Pipelines->PushConstants(Commands, Constants);
    LVulkanSceneDrawsLibrary::DrawBatches(Pass, 0, Pipeline);
    if (Pass.bTwoPasses)
    {
        LVulkanSceneDrawsLibrary::DrawBatches(Pass, Pass.SecondView * Pass.Batches.Num(), Pipeline);
    }
    vkCmdEndRendering(Commands);
}

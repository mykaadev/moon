#include "Rendering/Vulkan/Libraries/LVulkanParticlesLibrary.h"

#include "Rendering/Libraries/LParticleDrawsLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanMeshPassLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

bool LVulkanParticlesLibrary::IsDrawn(const FDrawScene& Scene)
{
    return !Scene.View.Particles.IsEmpty() && LVulkanMeshPassLibrary::GetPipeline(Scene.View.ViewMode) == EScenePipeline::Mesh;
}

void LVulkanParticlesLibrary::Record(FVulkanScenePass& Pass)
{
    const FDrawScene& Scene = *Pass.Scene;
    if (!IsDrawn(Scene))
    {
        return;
    }
    const TArray<int32> Seen = LParticleDrawsLibrary::FindSeen(Scene);
    const int32 Count = LParticleDrawsLibrary::Count(Scene, Seen);
    ENGINE_TRACE_COUNTER("Render.Particles", Count);
    if (Count == 0)
    {
        return;
    }
    FVulkanViewSlot& InFlight = Pass.GetSlot();
    {
        ENGINE_TRACE_SCOPE("Render.WriteParticles");
        Pass.Device->ReserveBuffer(InFlight.Particles, static_cast<uint64>(Count) * sizeof(FRenderParticle),
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Particles");
        Pass.Device->ReserveBuffer(InFlight.ParticleGroups, static_cast<uint64>(Seen.Num()) * sizeof(FDrawParticleGroup),
            VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Emitters");
        LParticleDrawsLibrary::Write(Scene, Seen, static_cast<FRenderParticle*>(InFlight.Particles->Mapped),
            static_cast<FDrawParticleGroup*>(InFlight.ParticleGroups->Mapped));
        Pass.Device->FlushBuffer(*InFlight.Particles);
        Pass.Device->FlushBuffer(*InFlight.ParticleGroups);
    }
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Particles");
    TakeSmoothed(Pass);
    const FVulkanSceneImages& Images = *Pass.Images;
    FGpuAccess Used[8] = {
        FGpuAccess(*Images.Light, EGpuUse::ColorTarget),
        FGpuAccess(*Images.Depth, EGpuUse::ShaderRead),
        FGpuAccess(*Pass.State->Exposure, EGpuUse::ShaderRead),
    };
    int32 UsedCount = 3;
    LVulkanShadowsLibrary::AddReadAccesses(Pass, Used, UsedCount);
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, TArrayView<const FGpuAccess>(Used, UsedCount));
    LVulkanPipelinesLibrary::BeginRendering(Pass.Commands, VkRect2D(VkOffset2D(0, 0), Pass.Size), Images.Light->View, VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_LOAD);
    LVulkanPipelinesLibrary::SetFullViewport(Pass.Commands, Pass.Size);
    const FSceneView& View = Scene.View;
    FParticleConstants Constants;
    Constants.Scene = InFlight.Constants->Address;
    Constants.Exposure = Pass.State->Exposure->Address;
    Constants.Particles = InFlight.Particles->Address;
    Constants.Groups = InFlight.ParticleGroups->Address;
    Constants.Right = View.Rotation.RotateVector(FVector::Right());
    Constants.DepthTexture = Images.Depth->TextureIndex;
    Constants.Up = View.Rotation.RotateVector(FVector::Up());
    Constants.NearClip = LMathLibrary::Max(View.NearClip, 0.01f);
    Constants.Eye = View.Eye;
    LVulkanSceneDrawsLibrary::Draw(Pass, EScenePipeline::Particles, Constants, 4, static_cast<uint32>(Count));
    vkCmdEndRendering(Pass.Commands);
}

void LVulkanParticlesLibrary::TakeSmoothed(FVulkanScenePass& Pass)
{
    if (!Pass.State->bSmoothed)
    {
        return;
    }
    FVulkanImage& Smoothed = Pass.GetLight();
    FVulkanImage& Light = *Pass.Images->Light;
    const FGpuAccess Copied[] = {FGpuAccess(Smoothed, EGpuUse::TransferRead), FGpuAccess(Light, EGpuUse::TransferWrite)};
    LVulkanBarriersLibrary::Use(Pass.Commands, Pass.Frame, Copied);
    VkImageCopy Region = VkImageCopy();
    Region.srcSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1);
    Region.dstSubresource = Region.srcSubresource;
    Region.extent = VkExtent3D(Pass.Size.width, Pass.Size.height, 1);
    vkCmdCopyImage(Pass.Commands, Smoothed.Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, Light.Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region);
    Pass.State->bLightHasParticles = true;
}

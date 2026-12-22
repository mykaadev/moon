#include "Rendering/Vulkan/Library/FVulkanMeshPass.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanAntiAliasing.h"
#include "Rendering/Vulkan/Library/FVulkanClouds.h"
#include "Rendering/Vulkan/Library/FVulkanClusters.h"
#include "Rendering/Vulkan/Library/FVulkanCulling.h"
#include "Rendering/Vulkan/Library/FVulkanLightGrid.h"
#include "Rendering/Vulkan/Library/FVulkanNight.h"
#include "Rendering/Vulkan/Library/FVulkanPipelines.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/Library/FVulkanShadows.h"
#include "Rendering/Vulkan/Library/FVulkanSky.h"
#include "Rendering/Vulkan/MGpuZone.h"
#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

#include <cstring>

// The most texels a surface moves out along its normal before shadow tests: less than the border of a shadow page,
// as filtering reads a texel and a half more
static constexpr float MostNormalBias = 2.4f;

void FVulkanMeshPass::WriteConstants(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FSceneView& View = Scene.View;
    FSceneConstants Constants;
    Constants.ViewProjection = Pass.ViewProjection;
    Constants.SunDirection = Shadows.Sun;
    Constants.SunLight = View.SunLight;
    Constants.SunLight.A = 0.0f;
    Constants.ViewForward = View.GetForward();
    Constants.ShadowDistance = View.Shadows.Distance;
    Constants.DepthBias = View.Shadows.DepthBias;
    Constants.NormalBias = FMath::Clamp(View.Shadows.NormalBias, 0.0f, MostNormalBias);
    Constants.Shadows = Shadows.Pages;
    Constants.Orthographic = View.IsPerspective() ? 0u : 1u;
    Constants.ViewMode = static_cast<uint32>(View.ViewMode);

    // The ground sends back its albedo's share of the sun's and the sky's light
    const float SunOnGround = FMath::Max(-View.SunDirection.GetSafeNormal().Z, 0.0f) / FMath::Pi;
    Constants.AmbientSky = View.SkyLight;
    Constants.AmbientGround = View.GroundAlbedo * (View.SunLight * SunOnGround + View.SkyLight);

    // The places past the ramp's end hold zeros
    const TArrayView<const FColor> Ramp = View.Ramp;
    for (int32 Index = 0; Index < 8; ++Index)
    {
        const FColor Color = Index < Ramp.Num() ? Ramp[Index] : FColor::Transparent();
        Constants.Ramp[Index] =
            FLinearColor(Color.R / 255.0f, Color.G / 255.0f, Color.B / 255.0f, Color.A / 255.0f);
    }

    FVulkanLightGrid::WriteConstants(Pass, Constants.LightGrid);
    FVulkanNight::WriteConstants(Pass, Constants);
    FVulkanClouds::WriteConstants(Pass, Constants.Clouds);
    FVulkanAntiAliasing::WriteConstants(Pass, Constants);
    FVulkanBuffer& Buffer = *Pass.GetSlot().Constants;
    std::memcpy(Buffer.Mapped, &Constants, sizeof(Constants));
    Pass.Device->FlushBuffer(Buffer);
}

void FVulkanMeshPass::Record(FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    // Occlusion culling draws last frame's seen meshes first, then what the second pass finds
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Meshes");
    RecordPass(Pass, Cull, 0);
    if (Pass.bTwoPasses)
    {
        FVulkanCulling::RecordSecondPass(Pass, Cull);
        RecordPass(Pass, Cull, 1);
    }
}

EScenePipeline FVulkanMeshPass::GetPipeline(ESceneViewMode Mode)
{
    switch (Mode)
    {
    case ESceneViewMode::Lit:
    case ESceneViewMode::ExposureFalseColor:
    case ESceneViewMode::History:
        return EScenePipeline::Mesh;
    case ESceneViewMode::Wireframe:
        return EScenePipeline::MeshWire;
    case ESceneViewMode::Complexity:
        return EScenePipeline::MeshComplexity;
    case ESceneViewMode::Unlit:
    case ESceneViewMode::Lighting:
    case ESceneViewMode::Draws:
    case ESceneViewMode::Instances:
    case ESceneViewMode::MipLevels:
    case ESceneViewMode::ShadowLevels:
    case ESceneViewMode::ShadowUpdates:
    case ESceneViewMode::ShadowPages:
    case ESceneViewMode::Moved:
    case ESceneViewMode::Lod:
    case ESceneViewMode::Uploaded:
    case ESceneViewMode::Occlusion:
    case ESceneViewMode::LightCells:
    case ESceneViewMode::Clusters:
    case ESceneViewMode::ClusterCull:
    case ESceneViewMode::LodError:
    case ESceneViewMode::ClusterBlocks:
    case ESceneViewMode::Velocity:
        return EScenePipeline::MeshDebug;
    }
    return EScenePipeline::Mesh;
}

void FVulkanMeshPass::RecordPass(FVulkanScenePass& Pass, const FCullConstants& Cull, int32 MeshPass)
{
    const VkCommandBuffer Commands = Pass.Commands;
    const FVulkanViewState& State = *Pass.State;
    const FVulkanSceneImages& Images = *Pass.Images;
    const FVulkanGpuScene& Gpu = *Pass.Gpu;
    const bool bDraws = !Pass.Batches.IsEmpty();
    FGpuAccess Accesses[14] = {
        FGpuAccess(*Images.Light, EGpuUse::ColorTarget),
        FGpuAccess(*Images.Depth, EGpuUse::DepthTarget),
        FGpuAccess(*State.Exposure, EGpuUse::ShaderRead),
    };
    int32 AccessCount = 3;
    if (bDraws)
    {
        Accesses[AccessCount++] = FGpuAccess(*Pass.GetSlot().DrawCommands, EGpuUse::IndirectRead);
        Accesses[AccessCount++] = FGpuAccess(*Pass.GetSlot().Visible, EGpuUse::ShaderRead);
        Accesses[AccessCount++] = FGpuAccess(*Gpu.Primitives, EGpuUse::ShaderRead);
        Accesses[AccessCount++] = FGpuAccess(*Gpu.Sections, EGpuUse::ShaderRead);
        Accesses[AccessCount++] = FGpuAccess(*Gpu.LastPrimitives, EGpuUse::ShaderRead);
        FVulkanClusters::AddAccesses(Pass, Accesses, AccessCount);
    }
    FVulkanShadows::AddReadAccesses(Pass, Accesses, AccessCount);
    FVulkanAntiAliasing::AddAccesses(Pass, Accesses, AccessCount);
    FVulkanBarriers::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Accesses, AccessCount));

    // The second pass draws over the first
    const VkRect2D Area = VkRect2D(VkOffset2D(0, 0), Pass.Size);
    const bool bSmoothed = State.bSmoothed;
    FVulkanPipelines::BeginRendering(Commands, Area, Images.Light->View, Images.Depth->View,
        MeshPass == 0 ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD, VkClearColorValue(),
        bSmoothed ? Images.Velocity->View : VK_NULL_HANDLE);
    FVulkanPipelines::SetFullViewport(Commands, Pass.Size);
    if (bDraws)
    {
        FMeshConstants Constants;
        Constants.Scene = Pass.GetSlot().Constants->Address;
        Constants.Exposure = State.Exposure->Address;
        Constants.Primitives = Gpu.Primitives->Address;
        Constants.Sections = Gpu.Sections->Address;
        Constants.Visible = Pass.GetSlot().Visible->Address;
        Constants.Materials = Pass.Meshes->GetMaterialBuffer().Address;
        Constants.Eye = Pass.Scene->View.Eye;
        Constants.Frame = static_cast<uint32>(Pass.Frame);
        Constants.Pass = MeshPass == 0 ? Cull.Pass : 2u;
        Constants.Batches = Pass.GetSlot().BatchDraws->Address;
        Constants.Clusters = Cull.Clusters;
        Constants.LastPrimitives = Gpu.LastPrimitives->Address;
        Pass.Pipelines->PushConstants(Commands, Constants);
    }
    const EScenePipeline Pipeline = GetPipeline(Pass.Scene->View.ViewMode);
    FVulkanSceneDraws::DrawBatches(Pass, MeshPass == 0 ? 0 : Pass.SecondView * Pass.Batches.Num(),
        bSmoothed && Pipeline == EScenePipeline::Mesh ? EScenePipeline::MovingMesh : Pipeline);

    // The sky last, so it is worked out only where no mesh of either pass is, and the stars over it
    if (MeshPass == 1 || !Pass.bTwoPasses)
    {
        if (bSmoothed)
        {
            // The sky's pipelines write no velocity, so they draw without its image
            vkCmdEndRendering(Commands);
            const FGpuAccess Drawn[] = {
                FGpuAccess(*Images.Light, EGpuUse::ColorTarget), FGpuAccess(*Images.Depth, EGpuUse::DepthTarget)};
            FVulkanBarriers::Use(Commands, Pass.Frame, Drawn);
            FVulkanPipelines::BeginRendering(
                Commands, Area, Images.Light->View, Images.Depth->View, VK_ATTACHMENT_LOAD_OP_LOAD);
            FVulkanPipelines::SetFullViewport(Commands, Pass.Size);
        }
        FVulkanSky::Draw(Pass);
        FVulkanNight::DrawStars(Pass);
    }
    vkCmdEndRendering(Commands);
}

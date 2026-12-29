#include "Rendering/Vulkan/Libraries/LVulkanMeshPassLibrary.h"

#include "Rendering/Libraries/LRenderViewsLibrary.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanAntiAliasingLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanCloudsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanClustersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanCullingLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanLightGridLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanNightLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSceneDrawsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSeeThroughLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanShadowsLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanSkyLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanVisibilityLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>

// The most texels a surface moves out along its normal before shadow tests: less than the border of a shadow page,
// as filtering reads a texel and a half more
static constexpr float MostNormalBias = 2.4f;

void LVulkanMeshPassLibrary::WriteConstants(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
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
    Constants.NormalBias = LMathLibrary::Clamp(View.Shadows.NormalBias, 0.0f, MostNormalBias);
    Constants.Shadows = Shadows.Pages;
    Constants.Orthographic = View.IsPerspective() ? 0u : 1u;
    Constants.ViewMode = static_cast<uint32>(View.ViewMode);
    Constants.Wind = Pass.Wind;
    Constants.Values = Pass.Values;
    Constants.Time = View.Time;

    // The ground sends back its albedo's share of the sun's and the sky's light
    const float SunOnGround = LMathLibrary::Max(-View.SunDirection.GetSafeNormal().Z, 0.0f) / LMathLibrary::Pi;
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

    LVulkanLightGridLibrary::WriteConstants(Pass, Constants.LightGrid);
    LVulkanNightLibrary::WriteConstants(Pass, Constants);
    LVulkanCloudsLibrary::WriteConstants(Pass, Constants.Clouds);
    LVulkanAntiAliasingLibrary::WriteConstants(Pass, Constants);
    LVulkanSeeThroughLibrary::WriteConstants(Pass, Constants);
    FVulkanBuffer& Buffer = *Pass.GetSlot().Constants;
    std::memcpy(Buffer.Mapped, &Constants, sizeof(Constants));
    Pass.Device->FlushBuffer(Buffer);
}

void LVulkanMeshPassLibrary::Record(FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    // Occlusion culling draws last frame's seen meshes first, then what the second pass finds
    const MGpuZone Zone(*Pass.Frames, Pass.Commands, "GPU.Meshes");
    RecordPass(Pass, Cull, 0);
    if (Pass.bTwoPasses)
    {
        LVulkanCullingLibrary::RecordSecondPass(Pass, Cull);
        RecordPass(Pass, Cull, 1);
    }
    LVulkanVisibilityLibrary::Resolve(Pass, Cull);
    RecordSky(Pass);
}

EScenePipeline LVulkanMeshPassLibrary::GetPipeline(ESceneViewMode Mode)
{
    switch (Mode)
    {
    case ESceneViewMode::Lit:
    case ESceneViewMode::ExposureFalseColor:
    case ESceneViewMode::History:
    case ESceneViewMode::ThinPixels:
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
    case ESceneViewMode::ClusterLevels:
    case ESceneViewMode::Uploaded:
    case ESceneViewMode::Occlusion:
    case ESceneViewMode::LightCells:
    case ESceneViewMode::Clusters:
    case ESceneViewMode::ClusterCull:
    case ESceneViewMode::DetailError:
    case ESceneViewMode::ClusterBlocks:
    case ESceneViewMode::Velocity:
    case ESceneViewMode::Triangles:
        return EScenePipeline::MeshDebug;
    case ESceneViewMode::Overdraw:
        return EScenePipeline::MeshOverdraw;
    }
    return EScenePipeline::Mesh;
}

FMeshConstants LVulkanMeshPassLibrary::MakeConstants(const FVulkanScenePass& Pass, const FCullConstants& Cull)
{
    const FVulkanViewState& State = *Pass.State;
    const FVulkanGpuScene& Gpu = *Pass.Gpu;
    FMeshConstants Constants;
    Constants.Scene = Pass.GetSlot().Constants->Address;
    Constants.Exposure = State.Exposure->Address;
    Constants.Primitives = Gpu.Primitives->Address;
    Constants.Sections = Gpu.Sections->Address;
    Constants.Visible = Pass.GetSlot().Visible->Address;
    Constants.Materials = Pass.Meshes->GetMaterialBuffer().Address;
    Constants.Eye = Pass.Scene->View.Eye;
    Constants.Frame = static_cast<uint32>(Pass.Frame);
    Constants.Pass = Cull.Pass;
    Constants.Batches = Pass.GetSlot().BatchDraws->Address;
    Constants.Clusters = Cull.Clusters;
    Constants.LastPrimitives = Gpu.LastPrimitives->Address;
    if (LVulkanVisibilityLibrary::IsUsed(Pass))
    {
        Constants.Shown = Pass.Images->Shown->TextureIndex;
    }
    Constants.Sources = Pass.GetSlot().MeshSources->Address;
    return Constants;
}

void LVulkanMeshPassLibrary::AddDrawAccesses(const FVulkanScenePass& Pass, TArrayView<FGpuAccess> Accesses, int32& Count)
{
    if (!Pass.Batches.IsEmpty())
    {
        Accesses[Count++] = FGpuAccess(*Pass.GetSlot().DrawCommands, EGpuUse::IndirectRead);
        Accesses[Count++] = FGpuAccess(*Pass.GetSlot().Visible, EGpuUse::ShaderRead);
        Accesses[Count++] = FGpuAccess(*Pass.Gpu->Primitives, EGpuUse::ShaderRead);
        Accesses[Count++] = FGpuAccess(*Pass.Gpu->Sections, EGpuUse::ShaderRead);
        Accesses[Count++] = FGpuAccess(*Pass.Gpu->LastPrimitives, EGpuUse::ShaderRead);
        LVulkanClustersLibrary::AddAccesses(Pass, Accesses, Count);
    }
    LVulkanShadowsLibrary::AddReadAccesses(Pass, Accesses, Count);
}

void LVulkanMeshPassLibrary::RecordPass(FVulkanScenePass& Pass, const FCullConstants& Cull, int32 MeshPass)
{
    const VkCommandBuffer Commands = Pass.Commands;
    const FVulkanViewState& State = *Pass.State;
    const FVulkanSceneImages& Images = *Pass.Images;
    const bool bDraws = !Pass.Batches.IsEmpty();
    const bool bShown = LVulkanVisibilityLibrary::IsUsed(Pass);
    FVulkanImage& Target = bShown ? *Images.Shown : *Images.Light;
    FGpuAccess Accesses[14] = {
        FGpuAccess(Target, EGpuUse::ColorTarget),
        FGpuAccess(*Images.Depth, EGpuUse::DepthTarget),
        FGpuAccess(*State.Exposure, EGpuUse::ShaderRead),
    };
    int32 AccessCount = 3;
    AddDrawAccesses(Pass, Accesses, AccessCount);
    const bool bMoving = State.bSmoothed && !bShown;
    if (bMoving)
    {
        LVulkanAntiAliasingLibrary::AddAccesses(Pass, Accesses, AccessCount);
    }
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Accesses, AccessCount));

    // The second pass draws over the first
    const VkRect2D Area = VkRect2D(VkOffset2D(0, 0), Pass.Size);
    LVulkanPipelinesLibrary::BeginRendering(Commands, Area, Target.View, Images.Depth->View,
        MeshPass == 0 ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD, VkClearColorValue(),
        bMoving ? Images.Velocity->View : VK_NULL_HANDLE);
    LVulkanPipelinesLibrary::SetFullViewport(Commands, Pass.Size);
    if (bDraws)
    {
        FMeshConstants Constants = MakeConstants(Pass, Cull);
        Constants.Pass = MeshPass == 0 ? Cull.Pass : 2u;
        Pass.Pipelines->PushConstants(Commands, Constants);
    }
    EScenePipeline Pipeline = bShown ? EScenePipeline::Visible : GetPipeline(Pass.Scene->View.ViewMode);
    if (bMoving && Pipeline == EScenePipeline::Mesh)
    {
        Pipeline = EScenePipeline::MovingMesh;
    }
    LVulkanSceneDrawsLibrary::DrawBatches(Pass, MeshPass == 0 ? 0 : Pass.SecondView * Pass.Batches.Num(), Pipeline);
    vkCmdEndRendering(Commands);
}

void LVulkanMeshPassLibrary::RecordSky(FVulkanScenePass& Pass)
{
    // After the meshes, so that the sky is worked out only where no mesh is, and the stars over it
    const VkCommandBuffer Commands = Pass.Commands;
    const FVulkanSceneImages& Images = *Pass.Images;
    const FGpuAccess Drawn[] = {
        FGpuAccess(*Images.Light, EGpuUse::ColorTarget), FGpuAccess(*Images.Depth, EGpuUse::DepthTarget)};
    LVulkanBarriersLibrary::Use(Commands, Pass.Frame, Drawn);
    LVulkanPipelinesLibrary::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Pass.Size), Images.Light->View,
        Images.Depth->View, VK_ATTACHMENT_LOAD_OP_LOAD);
    LVulkanPipelinesLibrary::SetFullViewport(Commands, Pass.Size);
    LVulkanSkyLibrary::Draw(Pass);
    LVulkanNightLibrary::DrawStars(Pass);
    vkCmdEndRendering(Commands);
}

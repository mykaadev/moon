#include "Rendering/Vulkan/Library/FVulkanMeshPass.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/Library/FVulkanCulling.h"
#include "Rendering/Vulkan/Library/FVulkanSceneDraws.h"
#include "Rendering/Vulkan/Library/FVulkanShadows.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"
#include "Rendering/Vulkan/VulkanShaderTypes.h"

void FVulkanMeshPass::WriteConstants(const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows)
{
    const FDrawScene& Scene = *Pass.Scene;
    const FSceneView& View = Scene.View;
    const FVector Sun = Shadows.Sun;
    FSceneConstants Constants{
        .ViewProjection = Scene.ViewProjection,
        .SunDirection = {Sun.X, Sun.Y, Sun.Z, 0.0f},
        .SunLight = {View.SunLight.R, View.SunLight.G, View.SunLight.B, 0.0f},
        .ViewForward = View.Rotation.RotateVector(FVector::Forward()),
        .ShadowDistance = View.Shadows.Distance,
        .DepthBias = View.Shadows.DepthBias,
        .NormalBias = View.Shadows.NormalBias,
        .Orthographic = View.Projection == ECameraProjection::Perspective ? 0u : 1u,
        .ViewMode = static_cast<uint32>(View.ViewMode),
    };
    MakeAmbient(View, Constants.AmbientSky, Constants.AmbientGround);
    FVulkanShadows::WriteCascades(Shadows, Constants);
    const TArrayView<const FColor> Ramp = FRenderViews::GetRamp(View.ViewMode);
    for (int32 Index = 0; Index < FMath::Min(Ramp.Num(), 8); ++Index)
    {
        const FColor Color = Ramp[Index];
        const float Channels[4] = {Color.R / 255.0f, Color.G / 255.0f, Color.B / 255.0f, Color.A / 255.0f};
        for (int32 Channel = 0; Channel < 4; ++Channel)
        {
            Constants.Ramp[Index][Channel] = Channels[Channel];
        }
    }

    // The renderer already kept at most the budget; the bound only guards the fixed array
    const int32 LightCount = FMath::Min(Scene.Lights.Num(), FLightCulling::MaxLights);
    Constants.LightCount = static_cast<uint32>(LightCount);
    for (int32 Index = 0; Index < LightCount; ++Index)
    {
        Constants.Lights[Index] = Scene.Lights[Index];
    }
    FVulkanBuffer& Buffer = *Pass.State->Constants[Pass.Slot];
    *static_cast<FSceneConstants*>(Buffer.Mapped) = Constants;
    Pass.Device->FlushBuffer(Buffer);
}

void FVulkanMeshPass::Record(const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows,
    const FCullConstants& Cull, bool bTwoPasses, int32 SecondView)
{
    // With occlusion culling, first what the camera saw last frame, then what the second pass finds the depth of those
    // leaves in sight
    Pass.Frames->BeginZone(Pass.Commands, "GPU.Meshes");
    RecordPass(Pass, Shadows, Cull, 0, SecondView);
    if (bTwoPasses)
    {
        FVulkanCulling::RecordSecondPass(Pass, Cull);
        RecordPass(Pass, Shadows, Cull, 1, SecondView);
    }
    Pass.Frames->EndZone(Pass.Commands);
}

EScenePipeline FVulkanMeshPass::GetPipeline(ESceneViewMode Mode)
{
    switch (Mode)
    {
    case ESceneViewMode::Lit:
    case ESceneViewMode::ExposureFalseColor:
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
    case ESceneViewMode::ShadowCascades:
    case ESceneViewMode::ShadowRegions:
    case ESceneViewMode::Moved:
    case ESceneViewMode::Lod:
    case ESceneViewMode::Uploaded:
    case ESceneViewMode::Occlusion:
        return EScenePipeline::MeshDebug;
    }
    return EScenePipeline::Mesh;
}

void FVulkanMeshPass::RecordPass(const FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows,
    const FCullConstants& Cull, int32 MeshPass, int32 SecondView)
{
    const VkCommandBuffer Commands = Pass.Commands;
    const FVulkanViewState& State = *Pass.State;
    const FVulkanSceneImages& Images = *Pass.Images;
    const FVulkanGpuScene& Gpu = *Pass.Gpu;
    const bool bDraws = !Pass.Batches.IsEmpty();
    FGpuAccess Accesses[9] = {
        {.Image = Images.Light.Get(), .Use = EGpuUse::ColorTarget},
        {.Image = Images.Depth.Get(), .Use = EGpuUse::DepthTarget},
        {.Buffer = State.Exposure.Get(), .Use = EGpuUse::ShaderRead},
    };
    int32 AccessCount = 3;
    if (bDraws)
    {
        Accesses[AccessCount++] = {.Buffer = State.DrawCommands[Pass.Slot].Get(), .Use = EGpuUse::IndirectRead};
        Accesses[AccessCount++] = {.Buffer = State.Visible[Pass.Slot].Get(), .Use = EGpuUse::ShaderRead};
        Accesses[AccessCount++] = {.Buffer = Gpu.Primitives.Get(), .Use = EGpuUse::ShaderRead};
        Accesses[AccessCount++] = {.Buffer = Gpu.Sections.Get(), .Use = EGpuUse::ShaderRead};
    }
    if (Shadows.CascadeCount > 0)
    {
        Accesses[AccessCount++] = {.Image = Shadows.Map, .Use = EGpuUse::ShaderRead};
    }
    FVulkanBarriers::Use(Commands, Pass.Frame, TArrayView<const FGpuAccess>(Accesses, AccessCount));

    // The second pass draws over the first
    const VkAttachmentLoadOp Load = MeshPass == 0 ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
    const VkRenderingAttachmentInfo ColorAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Images.Light->View,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = Load,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.color = {.float32 = {0.0f, 0.0f, 0.0f, 0.0f}}},
    };
    const VkRenderingAttachmentInfo DepthAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Images.Depth->View,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .loadOp = Load,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.depthStencil = {0.0f, 0}},
    };
    const VkRenderingInfo Rendering{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, Pass.Size},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &ColorAttachment,
        .pDepthAttachment = &DepthAttachment,
    };
    vkCmdBeginRendering(Commands, &Rendering);
    const VkViewport Viewport{
        0.0f, 0.0f, static_cast<float>(Pass.Size.width), static_cast<float>(Pass.Size.height), 0.0f, 1.0f};
    const VkRect2D Scissor{{0, 0}, Pass.Size};
    vkCmdSetViewport(Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Commands, 0, 1, &Scissor);
    if (bDraws)
    {
        const FMeshConstants Constants{
            .Scene = State.Constants[Pass.Slot]->Address,
            .Exposure = State.Exposure->Address,
            .Primitives = Gpu.Primitives->Address,
            .Sections = Gpu.Sections->Address,
            .Visible = State.Visible[Pass.Slot]->Address,
            .Materials = Pass.Device->GetMaterialBuffer().Address,
            .Eye = Pass.Scene->View.Eye,
            .Frame = static_cast<uint32>(Pass.Frame),
            .Pass = MeshPass == 0 ? Cull.Pass : 2u,
            .Unused = 0,
        };
        Pass.Pipelines->PushConstants(Commands, &Constants, sizeof(Constants));
    }
    FVulkanSceneDraws::DrawBatches(
        Pass, MeshPass == 0 ? 0 : SecondView * Pass.Batches.Num(), GetPipeline(Pass.Scene->View.ViewMode));
    vkCmdEndRendering(Commands);
}

void FVulkanMeshPass::MakeAmbient(const FSceneView& View, float (&OutSky)[4], float (&OutGround)[4])
{
    // The ground sends back its albedo's share of the sun's and the sky's light
    const float SunOnGround = FMath::Max(-View.SunDirection.GetSafeNormal().Z, 0.0f) / FMath::Pi;
    const FLinearColor& Sky = View.SkyLight;
    const FLinearColor& Sun = View.SunLight;
    const FLinearColor& Albedo = View.GroundAlbedo;
    OutSky[0] = Sky.R;
    OutSky[1] = Sky.G;
    OutSky[2] = Sky.B;
    OutGround[0] = Albedo.R * (Sun.R * SunOnGround + Sky.R);
    OutGround[1] = Albedo.G * (Sun.G * SunOnGround + Sky.G);
    OutGround[2] = Albedo.B * (Sun.B * SunOnGround + Sky.B);
}

#include "Rendering/Vulkan/MVulkanScene.h"

#include "Rendering/Data/FDrawList.h"
#include "Rendering/Data/FMeshData.h"
#include "Rendering/Library/FShaderLayout.h"
#include "Rendering/Library/FShadowCascades.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"

#include "Shaders/Bloom.layout.h"
#include "Shaders/Bloom.spv.h"
#include "Shaders/Cull.layout.h"
#include "Shaders/Cull.spv.h"
#include "Shaders/Exposure.layout.h"
#include "Shaders/Exposure.spv.h"
#include "Shaders/Mesh.layout.h"
#include "Shaders/Mesh.spv.h"
#include "Shaders/Probe.layout.h"
#include "Shaders/Probe.spv.h"
#include "Shaders/Shadow.layout.h"
#include "Shaders/Shadow.spv.h"
#include "Shaders/Tonemap.layout.h"
#include "Shaders/Tonemap.spv.h"

#include <cmath>
#include <cstddef>
#include <cstring>

// Frames a target may go without a scene before its images are released
static constexpr uint64 UnusedFrames = 120;

// The most cascades the sun's shadows have, and the views culling sees: the camera's, then each cascade's
static constexpr int32 MaxCascades = 4;
static constexpr int32 MaxViews = 1 + MaxCascades;

// The most images in the bloom chain, and the smallest side an image of it may have, in pixels
static constexpr int32 MaxBloomLevels = 7;
static constexpr uint32 SmallestBloomSide = 8;

// The bytes of push constants each pipeline layout takes
static constexpr uint32 PushConstantBytes = 128;

// One cascade of the sun's shadow map as the mesh shader reads it
struct FCascadeConstants final
{
    /** Eye-relative world space to the cascade's clip space, by column */
    float ViewProjection[16];

    /** Where its tile lies in the shared map: offset, then size, as shares of the map */
    float Tile[4];

    /** Centimeters across one texel, depth per centimeter along the light, one texel as a share of the tile */
    float TexelSize;
    float DepthPerCentimeter;
    float TileTexel;
    float Unused;
};
static_assert(sizeof(FCascadeConstants) == 96, "The mesh shader reads 96 bytes per cascade");

// The scene's constants as the mesh shader reads them
struct FSceneConstants final
{
    /** World to clip space, by column */
    float ViewProjection[16];

    /** The eye, then the sun's direction, the sun's light and the sky's light, each padded to four floats */
    float Eye[4];
    float SunDirection[4];
    float SunLight[4];
    float AmbientLight[4];

    /** The sun's shadow cascades, nearest first */
    FCascadeConstants Cascades[MaxCascades];

    /** Which way the eye looks, and how many cascades there are */
    float ViewForward[3];
    uint32 CascadeCount;

    /** The shadow map's texture index, how far shadows reach in centimeters, and the biases in texels */
    uint32 ShadowTexture;
    float ShadowDistance;
    float DepthBias;
    float NormalBias;

    /** One texel of the shadow map as a share of it; 1 for a view without perspective */
    float ShadowTexel[2];
    uint32 Orthographic;
    uint32 Unused;
};
static_assert(sizeof(FSceneConstants) == 560, "The mesh shader reads 560 bytes of scene constants");

// One placed mesh run as the shaders read it
struct FInstanceData final
{
    /** Mesh to world space, by column, relative to the eye */
    float World[16];

    /** The material; the emission's fourth value is 1 when it casts shadows */
    float BaseColor[4];
    float Emissive[4];

    /** The sphere around it: center and radius */
    float Sphere[4];
    float Metallic;
    float Roughness;
    uint32 Texture;

    /** Its draw */
    uint32 Batch;
};
static_assert(sizeof(FInstanceData) == 128, "The shaders read 128 bytes per instance");

// What the mesh shader gets
struct FMeshConstants final
{
    /** Where the scene's constants, the exposure, the instances and the visible lists are */
    VkDeviceAddress Scene;
    VkDeviceAddress Exposure;
    VkDeviceAddress Instances;
    VkDeviceAddress Visible;
};

// What the shadow shader gets
struct FShadowConstants final
{
    /** Eye-relative world space to the cascade's clip space, by column */
    float ViewProjection[16];

    /** Where the instances and the visible lists are */
    VkDeviceAddress Instances;
    VkDeviceAddress Visible;
};

// One view as the culling shader reads it
struct FCullView final
{
    /** Its planes, pointing in */
    float Planes[6][4];

    /** 1 when only shadow casters count */
    uint32 ShadowsOnly;
    uint32 Unused[3];
};
static_assert(sizeof(FCullView) == 112, "The culling shader reads 112 bytes per view");

// What the culling shader gets
struct FCullConstants final
{
    /** Where the instances, the draws, the visible lists and the views are */
    VkDeviceAddress Instances;
    VkDeviceAddress Commands;
    VkDeviceAddress Visible;
    VkDeviceAddress Views;

    /** How many instances there are, and how many draws each view has */
    uint32 Count;
    uint32 BatchCount;
};

// What the tonemap shader gets
struct FTonemapConstants final
{
    /** Where the exposure is */
    VkDeviceAddress Exposure;

    /** The scene light image's texture index */
    uint32 Texture;

    /** 0 for AgX, 1 for PBR Neutral */
    uint32 Tonemapper;

    /** The bloom image's texture index, 0 for none; how many images were added into it; the share mixed in */
    uint32 Bloom;
    uint32 BloomLevels;
    float BloomIntensity;

    /** 0 for the lit scene, 1 for false color */
    uint32 ViewMode;
};

// What the bloom shaders get
struct FBloomConstants final
{
    /** A pixel of the image read, as a share of its size */
    float SourceTexel[2];

    /** The image read */
    uint32 Source;

    /** 1 for the first step down */
    uint32 First;
};

// What the exposure shader gets
struct FExposureConstants final
{
    /** Where the exposure is */
    VkDeviceAddress Exposure;

    /** The scene light image's texture index */
    uint32 Texture;

    /** Seconds since the last frame */
    float DeltaTime;

    /** The set exposure value and the compensation */
    float ManualEv100;
    float Compensation;

    /** 1 to measure */
    uint32 Automatic;

    /** The range automatic exposure stays in, and how fast it follows */
    float MinimumEv100;
    float MaximumEv100;
    float Speed;
};

// What the probe shader gets
struct FProbeConstants final
{
    /** Where the exposure and the result are */
    VkDeviceAddress Exposure;
    VkDeviceAddress Result;

    /** The scene light image's texture index, and the pixel read */
    uint32 Texture;
    uint32 X;
    uint32 Y;
    uint32 Unused;
};

// What the probe shader writes
struct FProbeResult final
{
    /** The light in nits per color, and the pixel's coverage */
    float Light[4];

    /** The view's exposure value, and what scene light is multiplied by */
    float Ev100;
    float Exposure;
    float Unused[2];
};

// The exposure as the shaders keep it
struct FExposureState final
{
    float Ev100;
    float Exposure;
    float Scale;
    float Measured;
};

// Each struct above places its fields where the shaders that read it do
static_assert(FShaderLayout::Matches<FSceneConstants>(MeshLayout, "FSceneConstants"), "FSceneConstants differs from the mesh shader's");
static_assert(FShaderLayout::Matches<FCascadeConstants>(MeshLayout, "FCascade"), "FCascadeConstants differs from the mesh shader's FCascade");
static_assert(FShaderLayout::Matches<FInstanceData>(MeshLayout, "FInstance"), "FInstanceData differs from the mesh shader's FInstance");
static_assert(FShaderLayout::Matches<FExposureState>(MeshLayout, "FExposure"), "FExposureState differs from the mesh shader's FExposure");
static_assert(FShaderLayout::Matches<FMeshConstants>(MeshLayout, "FMeshConstants"), "FMeshConstants differs from the mesh shader's");
static_assert(FShaderLayout::Matches<FInstanceData>(CullLayout, "FInstance"), "FInstanceData differs from the culling shader's FInstance");
static_assert(FShaderLayout::Matches<FCullView>(CullLayout, "FCullView"), "FCullView differs from the culling shader's");
static_assert(FShaderLayout::Matches<FCullConstants>(CullLayout, "FCullConstants"), "FCullConstants differs from the culling shader's");
static_assert(FShaderLayout::Matches<FInstanceData>(ShadowLayout, "FInstance"), "FInstanceData differs from the shadow shader's FInstance");
static_assert(FShaderLayout::Matches<FShadowConstants>(ShadowLayout, "FShadowConstants"), "FShadowConstants differs from the shadow shader's");
static_assert(FShaderLayout::Matches<FTonemapConstants>(TonemapLayout, "FTonemapConstants"), "FTonemapConstants differs from the tonemap shader's");
static_assert(FShaderLayout::Matches<FBloomConstants>(BloomLayout, "FBloomConstants"), "FBloomConstants differs from the bloom shaders'");
static_assert(FShaderLayout::Matches<FExposureConstants>(ExposureLayout, "FExposureConstants"), "FExposureConstants differs from the exposure shader's");
static_assert(FShaderLayout::Matches<FProbeConstants>(ProbeLayout, "FProbeConstants"), "FProbeConstants differs from the probe shader's");
static_assert(FShaderLayout::Matches<FProbeResult>(ProbeLayout, "FProbeResult"), "FProbeResult differs from the probe shader's");

TResult<TUniquePtr<MVulkanScene>> MVulkanScene::Create(MVulkanDevice& InDevice)
{
    TUniquePtr<MVulkanScene> Scene(new MVulkanScene(InDevice));
    if (const TResult<void> Result = Scene->CreatePipelines(); Result.IsError())
    {
        return Result.GetError();
    }
    return Scene;
}

MVulkanScene::MVulkanScene(MVulkanDevice& InDevice)
    : Device(InDevice)
{
}

MVulkanScene::~MVulkanScene()
{
    const VkDevice Handle = Device.GetDevice();
    vkDeviceWaitIdle(Handle);
    for (auto& [Key, Targets] : Views)
    {
        ReleaseTargets(Targets);
    }
    for (const VkPipeline Pipeline : {MeshPipeline, ShadowPipeline, TonemapPipeline, ExposurePipeline, CullPipeline, ProbePipeline, DownsamplePipeline, UpsamplePipeline})
    {
        vkDestroyPipeline(Handle, Pipeline, nullptr);
    }
    vkDestroyPipelineLayout(Handle, GraphicsLayout, nullptr);
    vkDestroyPipelineLayout(Handle, ComputeLayout, nullptr);
}

void MVulkanScene::Record(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, const void* Key, uint64 Frame)
{
    const VkExtent2D Size{static_cast<uint32>(FMath::Max(Scene.ViewportSize.X, 1.0f)), static_cast<uint32>(FMath::Max(Scene.ViewportSize.Y, 1.0f))};
    FViewTargets& Targets = FindTargets(Key, Size);
    Targets.LastFrame = Frame;
    const int32 Slot = static_cast<int32>(Frame % 2);
    const FSceneView& View = Scene.View;

    // The sun's cascades, each a tile of one shared map: two across, then two down
    const TArray<FShadowCascade> Cascades = Scene.Meshes.IsEmpty() ? TArray<FShadowCascade>() : FShadowCascades::Build(View, static_cast<float>(Size.width) / static_cast<float>(Size.height));
    const int32 CascadeCount = FMath::Min(Cascades.Num(), MaxCascades);
    const int32 Resolution = FMath::Clamp(View.ShadowResolution, 256, 4096);
    const int32 Columns = CascadeCount > 1 ? 2 : 1;
    const int32 Rows = CascadeCount > 2 ? 2 : 1;
    if (CascadeCount > 0)
    {
        ReserveShadowMap(Targets, static_cast<uint32>(Resolution * Columns), static_cast<uint32>(Resolution * Rows));
    }

    // The scene's constants, written where this frame's GPU work reads them
    FSceneConstants Constants{};
    std::memcpy(Constants.ViewProjection, Scene.ViewProjection.M, sizeof(Constants.ViewProjection));
    const FVector Sun = View.SunDirection.GetSafeNormal();
    const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
    const float SunDirection[4] = {Sun.X, Sun.Y, Sun.Z, 0.0f};
    const float SunLight[4] = {View.SunLight.R, View.SunLight.G, View.SunLight.B, 0.0f};
    const float AmbientLight[4] = {View.SkyLight.R, View.SkyLight.G, View.SkyLight.B, 0.0f};
    const float ViewForward[3] = {Forward.X, Forward.Y, Forward.Z};
    std::memcpy(Constants.SunDirection, SunDirection, sizeof(SunDirection));
    std::memcpy(Constants.SunLight, SunLight, sizeof(SunLight));
    std::memcpy(Constants.AmbientLight, AmbientLight, sizeof(AmbientLight));
    std::memcpy(Constants.ViewForward, ViewForward, sizeof(ViewForward));
    Constants.CascadeCount = static_cast<uint32>(CascadeCount);
    Constants.ShadowTexture = Targets.ShadowMap.IsValid() ? Targets.ShadowMap->TextureIndex : 0u;
    Constants.ShadowDistance = View.ShadowDistance;
    Constants.DepthBias = View.ShadowDepthBias;
    Constants.NormalBias = View.ShadowNormalBias;
    Constants.ShadowTexel[0] = 1.0f / static_cast<float>(Resolution * Columns);
    Constants.ShadowTexel[1] = 1.0f / static_cast<float>(Resolution * Rows);
    Constants.Orthographic = View.Projection == ECameraProjection::Perspective ? 0u : 1u;
    for (int32 Index = 0; Index < CascadeCount; ++Index)
    {
        FCascadeConstants& Cascade = Constants.Cascades[Index];
        std::memcpy(Cascade.ViewProjection, Cascades[Index].ViewProjection.M, sizeof(Cascade.ViewProjection));
        const float Tile[4] = {static_cast<float>(Index % Columns) / static_cast<float>(Columns), static_cast<float>(Index / Columns) / static_cast<float>(Rows), 1.0f / static_cast<float>(Columns), 1.0f / static_cast<float>(Rows)};
        std::memcpy(Cascade.Tile, Tile, sizeof(Tile));
        Cascade.TexelSize = Cascades[Index].TexelSize;
        Cascade.DepthPerCentimeter = 1.0f / FMath::Max(Cascades[Index].DepthRange, 1.0f);
        Cascade.TileTexel = 1.0f / static_cast<float>(Resolution);
    }
    FVulkanBuffer& ConstantBuffer = *Targets.Constants[Slot];
    std::memcpy(ConstantBuffer.Mapped, &Constants, sizeof(Constants));
    vmaFlushAllocation(Device.GetAllocator(), ConstantBuffer.Allocation, 0, VK_WHOLE_SIZE);

    // The meshes, grouped into draws, then culled on the GPU: each view's draws show only the instances it sees
    const TArray<FBatch> Batches = WriteInstances(Scene, Targets, Slot, 1 + CascadeCount);
    Frames.BeginZone(Commands, "GPU.Scene");
    MVulkanDevice::WaitForWrites(Commands);
    const VkDescriptorSet TextureSet = Device.GetTextureSet();
    if (!Batches.IsEmpty())
    {
        Frames.BeginZone(Commands, "GPU.Culling");
        FCullView* const CullViews = static_cast<FCullView*>(Targets.CullViews[Slot]->Mapped);
        CullViews[0] = {};
        Scene.ViewProjection.GetViewPlanes(CullViews[0].Planes);
        for (int32 Index = 0; Index < CascadeCount; ++Index)
        {
            // Casters between the sun and the box still cast, so the plane on the sun's side is left open
            FCullView& Cascade = CullViews[1 + Index];
            Cascade = {};
            Cascades[Index].ViewProjection.GetViewPlanes(Cascade.Planes);
            const float Open[4] = {0.0f, 0.0f, 0.0f, 1.0f};
            std::memcpy(Cascade.Planes[4], Open, sizeof(Open));
            Cascade.ShadowsOnly = 1;
        }
        vmaFlushAllocation(Device.GetAllocator(), Targets.CullViews[Slot]->Allocation, 0, VK_WHOLE_SIZE);
        const FCullConstants Cull{
            .Instances = Targets.Instances[Slot]->Address,
            .Commands = Targets.DrawCommands[Slot]->Address,
            .Visible = Targets.Visible[Slot]->Address,
            .Views = Targets.CullViews[Slot]->Address,
            .Count = static_cast<uint32>(Scene.Meshes.Num()),
            .BatchCount = static_cast<uint32>(Batches.Num()),
        };
        vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_COMPUTE, CullPipeline);
        vkCmdPushConstants(Commands, ComputeLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Cull), &Cull);
        vkCmdDispatch(Commands, (Cull.Count + 63) / 64, static_cast<uint32>(1 + CascadeCount), 1);
        MVulkanDevice::WaitForWrites(Commands);
        Frames.EndZone(Commands);
        if (CascadeCount > 0)
        {
            Frames.BeginZone(Commands, "GPU.Shadows");
            RecordShadows(Commands, Targets, Slot, Batches, TArrayView<const FShadowCascade>(Cascades.GetData(), CascadeCount), Resolution);
            Frames.EndZone(Commands);
        }
    }

    Frames.BeginZone(Commands, "GPU.Meshes");
    MVulkanDevice::TransitionImage(Commands, *Targets.Light, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    MVulkanDevice::TransitionImage(Commands, *Targets.Depth, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
    const VkRenderingAttachmentInfo ColorAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Targets.Light->View,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.color = {.float32 = {0.0f, 0.0f, 0.0f, 0.0f}}},
    };
    const VkRenderingAttachmentInfo DepthAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Targets.Depth->View,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_DONT_CARE,
        .clearValue = {.depthStencil = {0.0f, 0}},
    };
    const VkRenderingInfo Rendering{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, Size},
        .layerCount = 1,
        .colorAttachmentCount = 1,
        .pColorAttachments = &ColorAttachment,
        .pDepthAttachment = &DepthAttachment,
    };
    vkCmdBeginRendering(Commands, &Rendering);
    const VkViewport Viewport{0.0f, 0.0f, static_cast<float>(Size.width), static_cast<float>(Size.height), 0.0f, 1.0f};
    const VkRect2D Scissor{{0, 0}, Size};
    vkCmdSetViewport(Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Commands, 0, 1, &Scissor);
    if (!Batches.IsEmpty())
    {
        vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, MeshPipeline);
        vkCmdBindDescriptorSets(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, GraphicsLayout, 0, 1, &TextureSet, 0, nullptr);
        const FMeshConstants Draw{
            .Scene = ConstantBuffer.Address,
            .Exposure = Targets.Exposure->Address,
            .Instances = Targets.Instances[Slot]->Address,
            .Visible = Targets.Visible[Slot]->Address,
        };
        vkCmdPushConstants(Commands, GraphicsLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Draw), &Draw);
    }
    for (int32 Index = 0; Index < Batches.Num(); ++Index)
    {
        const VkDeviceSize Offset = 0;
        vkCmdBindVertexBuffers(Commands, 0, 1, &Batches[Index].Vertices->Buffer, &Offset);
        vkCmdBindIndexBuffer(Commands, Batches[Index].Indices->Buffer, 0, VK_INDEX_TYPE_UINT32);
        vkCmdDrawIndexedIndirect(Commands, Targets.DrawCommands[Slot]->Buffer, static_cast<VkDeviceSize>(Index) * sizeof(VkDrawIndexedIndirectCommand), 1, sizeof(VkDrawIndexedIndirectCommand));
    }
    vkCmdEndRendering(Commands);
    MVulkanDevice::TransitionImage(Commands, *Targets.Light, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    Frames.EndZone(Commands);

    // The exposure, from what was drawn
    Frames.BeginZone(Commands, "GPU.Exposure");
    const FExposureConstants Exposure{
        .Exposure = Targets.Exposure->Address,
        .Texture = Targets.Light->TextureIndex,
        .DeltaTime = Scene.DeltaTime,
        .ManualEv100 = View.ExposureValue,
        .Compensation = View.ExposureCompensation,
        .Automatic = View.bAutoExposure ? 1u : 0u,
        .MinimumEv100 = View.MinimumExposureValue,
        .MaximumEv100 = View.MaximumExposureValue,
        .Speed = View.AdaptationSpeed,
    };
    vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_COMPUTE, ExposurePipeline);
    vkCmdBindDescriptorSets(Commands, VK_PIPELINE_BIND_POINT_COMPUTE, ComputeLayout, 0, 1, &TextureSet, 0, nullptr);
    vkCmdPushConstants(Commands, ComputeLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Exposure), &Exposure);
    vkCmdDispatch(Commands, 1, 1, 1);
    MVulkanDevice::WaitForWrites(Commands);

    // The light at the probe's pixel, in nits, for the CPU to read once the frame is done
    Targets.ProbePixels[Slot].Reset();
    if (Scene.ProbePixel.IsSet())
    {
        const FVector2 Pixel = Scene.ProbePixel.GetValue();
        const FProbeConstants Probe{
            .Exposure = Targets.Exposure->Address,
            .Result = Targets.ProbeResults[Slot]->Address,
            .Texture = Targets.Light->TextureIndex,
            .X = static_cast<uint32>(FMath::Clamp(static_cast<int32>(Pixel.X), 0, static_cast<int32>(Size.width) - 1)),
            .Y = static_cast<uint32>(FMath::Clamp(static_cast<int32>(Pixel.Y), 0, static_cast<int32>(Size.height) - 1)),
            .Unused = 0,
        };
        vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_COMPUTE, ProbePipeline);
        vkCmdPushConstants(Commands, ComputeLayout, VK_SHADER_STAGE_COMPUTE_BIT, 0, sizeof(Probe), &Probe);
        vkCmdDispatch(Commands, 1, 1, 1);
        MVulkanDevice::WaitForWrites(Commands);
        Targets.ProbePixels[Slot] = FVector2{static_cast<float>(Probe.X), static_cast<float>(Probe.Y)};
    }
    Frames.EndZone(Commands);

    if (HasBloom(Scene))
    {
        Frames.BeginZone(Commands, "GPU.Bloom");
        ReserveBloom(Targets);
        RecordBloom(Commands, Targets);
        Frames.EndZone(Commands);
    }
    Frames.EndZone(Commands);
}

void MVulkanScene::RecordShadows(VkCommandBuffer Commands, FViewTargets& Targets, int32 Slot, TArrayView<const FBatch> Batches, TArrayView<const FShadowCascade> Cascades, int32 Resolution)
{
    FVulkanImage& Map = *Targets.ShadowMap;
    MVulkanDevice::TransitionImage(Commands, Map, VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL);
    const VkRenderingAttachmentInfo DepthAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Map.View,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.depthStencil = {0.0f, 0}},
    };
    const VkRenderingInfo Rendering{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = {{0, 0}, Map.Extent},
        .layerCount = 1,
        .pDepthAttachment = &DepthAttachment,
    };
    vkCmdBeginRendering(Commands, &Rendering);
    vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, ShadowPipeline);
    const int32 Columns = Cascades.Num() > 1 ? 2 : 1;
    for (int32 Cascade = 0; Cascade < Cascades.Num(); ++Cascade)
    {
        const int32 Left = (Cascade % Columns) * Resolution;
        const int32 Top = (Cascade / Columns) * Resolution;
        const VkViewport Viewport{static_cast<float>(Left), static_cast<float>(Top), static_cast<float>(Resolution), static_cast<float>(Resolution), 0.0f, 1.0f};
        const VkRect2D Scissor{{Left, Top}, {static_cast<uint32>(Resolution), static_cast<uint32>(Resolution)}};
        vkCmdSetViewport(Commands, 0, 1, &Viewport);
        vkCmdSetScissor(Commands, 0, 1, &Scissor);
        FShadowConstants Constants{.ViewProjection = {}, .Instances = Targets.Instances[Slot]->Address, .Visible = Targets.Visible[Slot]->Address};
        std::memcpy(Constants.ViewProjection, Cascades[Cascade].ViewProjection.M, sizeof(Constants.ViewProjection));
        vkCmdPushConstants(Commands, GraphicsLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Constants), &Constants);

        // The cascade's draws follow the camera's and those of the cascades before it
        const int32 FirstCommand = (1 + Cascade) * Batches.Num();
        for (int32 Index = 0; Index < Batches.Num(); ++Index)
        {
            const VkDeviceSize Offset = 0;
            vkCmdBindVertexBuffers(Commands, 0, 1, &Batches[Index].Vertices->Buffer, &Offset);
            vkCmdBindIndexBuffer(Commands, Batches[Index].Indices->Buffer, 0, VK_INDEX_TYPE_UINT32);
            vkCmdDrawIndexedIndirect(Commands, Targets.DrawCommands[Slot]->Buffer, static_cast<VkDeviceSize>(FirstCommand + Index) * sizeof(VkDrawIndexedIndirectCommand), 1, sizeof(VkDrawIndexedIndirectCommand));
        }
    }
    vkCmdEndRendering(Commands);
    MVulkanDevice::TransitionImage(Commands, Map, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void MVulkanScene::RecordBloom(VkCommandBuffer Commands, FViewTargets& Targets)
{
    // Down: each image a filtered average of the one before, the first of the scene's light
    for (int32 Level = 0; Level < Targets.Bloom.Num(); ++Level)
    {
        FVulkanImage& Source = Level == 0 ? *Targets.Light : *Targets.Bloom[Level - 1];
        FVulkanImage& Target = *Targets.Bloom[Level];
        MVulkanDevice::TransitionImage(Commands, Source, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        const FBloomConstants Constants{
            .SourceTexel = {1.0f / static_cast<float>(Source.Extent.width), 1.0f / static_cast<float>(Source.Extent.height)},
            .Source = Source.TextureIndex,
            .First = Level == 0 ? 1u : 0u,
        };
        DrawOver(Commands, Target, DownsamplePipeline, &Constants, sizeof(Constants), false);
    }

    // Up: each image adds the blurred one below it
    for (int32 Level = Targets.Bloom.Num() - 2; Level >= 0; --Level)
    {
        FVulkanImage& Source = *Targets.Bloom[Level + 1];
        FVulkanImage& Target = *Targets.Bloom[Level];
        MVulkanDevice::TransitionImage(Commands, Source, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        const FBloomConstants Constants{
            .SourceTexel = {1.0f / static_cast<float>(Source.Extent.width), 1.0f / static_cast<float>(Source.Extent.height)},
            .Source = Source.TextureIndex,
            .First = 0,
        };
        DrawOver(Commands, Target, UpsamplePipeline, &Constants, sizeof(Constants), true);
    }
    MVulkanDevice::TransitionImage(Commands, *Targets.Bloom[0], VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
}

void MVulkanScene::DrawOver(VkCommandBuffer Commands, FVulkanImage& Target, VkPipeline Pipeline, const void* Constants, uint32 ConstantBytes, bool bLoad)
{
    MVulkanDevice::TransitionImage(Commands, Target, VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL);
    const VkRenderingAttachmentInfo Attachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Target.View,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = bLoad ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_DONT_CARE,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
    };
    const VkRenderingInfo Rendering{.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, Target.Extent}, .layerCount = 1, .colorAttachmentCount = 1, .pColorAttachments = &Attachment};
    vkCmdBeginRendering(Commands, &Rendering);
    const VkViewport Viewport{0.0f, 0.0f, static_cast<float>(Target.Extent.width), static_cast<float>(Target.Extent.height), 0.0f, 1.0f};
    const VkRect2D Scissor{{0, 0}, Target.Extent};
    vkCmdSetViewport(Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Commands, 0, 1, &Scissor);
    const VkDescriptorSet TextureSet = Device.GetTextureSet();
    vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, Pipeline);
    vkCmdBindDescriptorSets(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, GraphicsLayout, 0, 1, &TextureSet, 0, nullptr);
    vkCmdPushConstants(Commands, GraphicsLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, ConstantBytes, Constants);
    vkCmdDraw(Commands, 3, 1, 0, 0);
    vkCmdEndRendering(Commands);
}

bool MVulkanScene::HasBloom(const FDrawScene& Scene)
{
    return Scene.View.BloomIntensity > 0.0f && Scene.View.ViewMode == ESceneViewMode::Lit;
}

void MVulkanScene::Composite(VkCommandBuffer Commands, const FDrawScene& Scene, const void* Key)
{
    const FViewTargets* const Targets = Views.Find(reinterpret_cast<uint64>(Key));
    if (Targets == nullptr)
    {
        return;
    }
    const VkViewport Viewport{Scene.ViewportPosition.X, Scene.ViewportPosition.Y, FMath::Max(Scene.ViewportSize.X, 1.0f), FMath::Max(Scene.ViewportSize.Y, 1.0f), 0.0f, 1.0f};
    const VkRect2D Scissor{{static_cast<int32>(FMath::Max(Scene.ViewportPosition.X, 0.0f)), static_cast<int32>(FMath::Max(Scene.ViewportPosition.Y, 0.0f))}, Targets->Light->Extent};
    vkCmdSetViewport(Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Commands, 0, 1, &Scissor);
    const VkDescriptorSet TextureSet = Device.GetTextureSet();
    const bool bBloom = HasBloom(Scene) && !Targets->Bloom.IsEmpty();
    const FTonemapConstants Constants{
        .Exposure = Targets->Exposure->Address,
        .Texture = Targets->Light->TextureIndex,
        .Tonemapper = Scene.View.Tonemapper == ETonemapper::AgX ? 0u : 1u,
        .Bloom = bBloom ? Targets->Bloom[0]->TextureIndex : 0u,
        .BloomLevels = static_cast<uint32>(Targets->Bloom.Num()),
        .BloomIntensity = FMath::Clamp(Scene.View.BloomIntensity, 0.0f, 1.0f),
        .ViewMode = Scene.View.ViewMode == ESceneViewMode::ExposureFalseColor ? 1u : 0u,
    };
    vkCmdBindPipeline(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, TonemapPipeline);
    vkCmdBindDescriptorSets(Commands, VK_PIPELINE_BIND_POINT_GRAPHICS, GraphicsLayout, 0, 1, &TextureSet, 0, nullptr);
    vkCmdPushConstants(Commands, GraphicsLayout, VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, 0, sizeof(Constants), &Constants);
    vkCmdDraw(Commands, 3, 1, 0, 0);
}

TArray<MVulkanScene::FBatch> MVulkanScene::WriteInstances(const FDrawScene& Scene, FViewTargets& Targets, int32 Slot, int32 ViewCount)
{
    const int32 Count = Scene.Meshes.Num();
    TArray<FBatch> Batches;
    if (Count == 0)
    {
        return Batches;
    }

    // Instances of the same run of the same mesh side by side, so each run is one draw
    TArray<int32> Order;
    Order.Reserve(Count);
    for (int32 Index = 0; Index < Count; ++Index)
    {
        Order.Add(Index);
    }
    Order.Sort([&Scene](int32 Left, int32 Right)
    {
        const FDrawMesh& A = Scene.Meshes[Left];
        const FDrawMesh& B = Scene.Meshes[Right];
        if (A.Vertices != B.Vertices)
        {
            return reinterpret_cast<uintptr_t>(A.Vertices) < reinterpret_cast<uintptr_t>(B.Vertices);
        }
        return A.FirstIndex < B.FirstIndex;
    });

    const uint64 Lists = static_cast<uint64>(ViewCount);
    Reserve(Targets.Instances[Slot], static_cast<uint64>(Count) * sizeof(FInstanceData), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Instances");
    Reserve(Targets.Visible[Slot], Lists * static_cast<uint64>(Count) * sizeof(uint32), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Visible instances");
    Reserve(Targets.DrawCommands[Slot], Lists * static_cast<uint64>(Count) * sizeof(VkDrawIndexedIndirectCommand), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, true, "Draws");
    FInstanceData* const Instances = static_cast<FInstanceData*>(Targets.Instances[Slot]->Mapped);
    VkDrawIndexedIndirectCommand* const Draws = static_cast<VkDrawIndexedIndirectCommand*>(Targets.DrawCommands[Slot]->Mapped);
    for (int32 Position = 0; Position < Count; ++Position)
    {
        const FDrawMesh& Mesh = Scene.Meshes[Order[Position]];
        // Compared with its own copy: the draws' memory is for the GPU, and reading it back is slow
        const bool bNewBatch = Batches.IsEmpty() || Batches.Last().Vertices != Mesh.Vertices || Batches.Last().FirstIndex != Mesh.FirstIndex;
        if (bNewBatch)
        {
            Draws[Batches.Num()] = {.indexCount = Mesh.IndexCount, .instanceCount = 0, .firstIndex = Mesh.FirstIndex, .vertexOffset = 0, .firstInstance = static_cast<uint32>(Position)};
            Batches.Add({.Vertices = Mesh.Vertices, .Indices = Mesh.Indices, .FirstIndex = Mesh.FirstIndex});
        }

        // The sphere moves with the mesh and grows with its largest scale
        const FVector Center = Mesh.World.TransformPoint(Mesh.BoundsCenter);
        float LargestScale = 0.0f;
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            const float Length = FMath::Sqrt(Mesh.World.M[Axis][0] * Mesh.World.M[Axis][0] + Mesh.World.M[Axis][1] * Mesh.World.M[Axis][1] + Mesh.World.M[Axis][2] * Mesh.World.M[Axis][2]);
            LargestScale = FMath::Max(LargestScale, Length);
        }
        FInstanceData& Instance = Instances[Position];
        std::memcpy(Instance.World, Mesh.World.M, sizeof(Instance.World));
        const float BaseColor[4] = {Mesh.BaseColor.R, Mesh.BaseColor.G, Mesh.BaseColor.B, Mesh.BaseColor.A};
        const float Emissive[4] = {Mesh.Emissive.R, Mesh.Emissive.G, Mesh.Emissive.B, Mesh.bCastShadows ? 1.0f : 0.0f};
        const float Sphere[4] = {Center.X, Center.Y, Center.Z, Mesh.BoundsRadius * LargestScale};
        std::memcpy(Instance.BaseColor, BaseColor, sizeof(BaseColor));
        std::memcpy(Instance.Emissive, Emissive, sizeof(Emissive));
        std::memcpy(Instance.Sphere, Sphere, sizeof(Sphere));
        Instance.Metallic = Mesh.Metallic;
        Instance.Roughness = Mesh.Roughness;
        Instance.Texture = Mesh.Texture;
        Instance.Batch = static_cast<uint32>(Batches.Num() - 1);
    }

    // Each other view has the same draws, with a visible list of its own after the camera's
    const int32 BatchCount = Batches.Num();
    for (int32 View = 1; View < ViewCount; ++View)
    {
        for (int32 Batch = 0; Batch < BatchCount; ++Batch)
        {
            VkDrawIndexedIndirectCommand& Copy = Draws[View * BatchCount + Batch];
            Copy = Draws[Batch];
            Copy.firstInstance += static_cast<uint32>(View * Count);
        }
    }
    vmaFlushAllocation(Device.GetAllocator(), Targets.Instances[Slot]->Allocation, 0, VK_WHOLE_SIZE);
    vmaFlushAllocation(Device.GetAllocator(), Targets.DrawCommands[Slot]->Allocation, 0, VK_WHOLE_SIZE);
    return Batches;
}

void MVulkanScene::Reserve(TUniquePtr<FVulkanBuffer>& Buffer, uint64 Bytes, VkBufferUsageFlags Usage, bool bMapped, FStringView Label)
{
    if (Buffer.IsValid() && Buffer->Size >= Bytes)
    {
        return;
    }
    Device.ReleaseLater(MoveTemp(Buffer));

    // Room to grow, so a busier frame rarely makes a new buffer
    TResult<TUniquePtr<FVulkanBuffer>> Created = Device.CreateBuffer(FMath::Max<uint64>(Bytes + Bytes / 2, 4096), Usage, bMapped, Label);
    ENGINE_CHECKF(Created.IsOk(), "{}", Created.GetError().Message);
    Buffer = Created.StealValue();
}

void MVulkanScene::ReleaseTargets(FViewTargets& Targets)
{
    Device.ReleaseLater(MoveTemp(Targets.Light));
    Device.ReleaseLater(MoveTemp(Targets.Depth));
    Device.ReleaseLater(MoveTemp(Targets.ShadowMap));
    for (TUniquePtr<FVulkanImage>& Level : Targets.Bloom)
    {
        Device.ReleaseLater(MoveTemp(Level));
    }
    Targets.Bloom.Clear();
    Device.ReleaseLater(MoveTemp(Targets.Exposure));
    for (int32 Slot = 0; Slot < 2; ++Slot)
    {
        Device.ReleaseLater(MoveTemp(Targets.Constants[Slot]));
        Device.ReleaseLater(MoveTemp(Targets.Instances[Slot]));
        Device.ReleaseLater(MoveTemp(Targets.DrawCommands[Slot]));
        Device.ReleaseLater(MoveTemp(Targets.Visible[Slot]));
        Device.ReleaseLater(MoveTemp(Targets.CullViews[Slot]));
        Device.ReleaseLater(MoveTemp(Targets.ProbeResults[Slot]));
    }
}

void MVulkanScene::ReleaseUnused(uint64 Frame)
{
    for (const uint64 Key : Views.GetKeys())
    {
        FViewTargets& Targets = Views.FindChecked(Key);
        if (Targets.LastFrame + UnusedFrames < Frame)
        {
            ReleaseTargets(Targets);
            Views.Remove(Key);
        }
    }
}

void MVulkanScene::ReadFinished(int32 Slot)
{
    for (auto& [Key, Targets] : Views)
    {
        if (!Targets.ProbePixels[Slot].IsSet() || !Targets.ProbeResults[Slot].IsValid())
        {
            continue;
        }
        const FVulkanBuffer& Buffer = *Targets.ProbeResults[Slot];
        vmaInvalidateAllocation(Device.GetAllocator(), Buffer.Allocation, 0, VK_WHOLE_SIZE);
        FProbeResult Result;
        std::memcpy(&Result, Buffer.Mapped, sizeof(Result));

        // A light meter's exposure value for a luminance L in nits is log2(L * 100 / 12.5)
        FLightProbe Probe;
        Probe.Pixel = Targets.ProbePixels[Slot].GetValue();
        Probe.Light = {Result.Light[0], Result.Light[1], Result.Light[2], Result.Light[3]};
        Probe.Luminance = 0.2126f * Result.Light[0] + 0.7152f * Result.Light[1] + 0.0722f * Result.Light[2];
        Probe.Ev100 = std::log2(FMath::Max(Probe.Luminance, 1.0e-10f) * 8.0f);
        Probe.Stops = std::log2(FMath::Max(Probe.Luminance * Result.Exposure, 1.0e-10f) / 0.18f);
        Probe.ViewEv100 = std::log2(1.0f / (1.2f * FMath::Max(Result.Exposure, 1.0e-30f)));
        Targets.Probe = Probe;
        Targets.ProbePixels[Slot].Reset();
    }
}

TOptional<FLightProbe> MVulkanScene::GetLightProbe(const void* Key) const
{
    const FViewTargets* const Targets = Views.Find(reinterpret_cast<uint64>(Key));
    if (Targets == nullptr)
    {
        return {};
    }
    return Targets->Probe;
}

bool MVulkanScene::ReloadShader(FStringView Name, TArrayView<const uint32> Spirv, TResult<void>& OutResult)
{
    // Each shader file's pipelines, made again from it
    TArray<VkPipeline*> Targets;
    TArray<TResult<VkPipeline>> Created;
    if (Name == "Mesh")
    {
        Targets.Add(&MeshPipeline);
        Created.Add(CreateGraphicsPipeline(Spirv, "FragmentMain", EVertexInput::Mesh, LightFormat, DepthFormat, EBlend::None, "Meshes"));
    }
    else if (Name == "Shadow")
    {
        Targets.Add(&ShadowPipeline);
        Created.Add(CreateGraphicsPipeline(Spirv, nullptr, EVertexInput::Position, VK_FORMAT_UNDEFINED, DepthFormat, EBlend::None, "Shadows"));
    }
    else if (Name == "Tonemap")
    {
        Targets.Add(&TonemapPipeline);
        Created.Add(CreateGraphicsPipeline(Spirv, "FragmentMain", EVertexInput::None, MVulkanFrames::ColorFormat, VK_FORMAT_UNDEFINED, EBlend::Over, "Tonemap"));
    }
    else if (Name == "Bloom")
    {
        Targets.Add(&DownsamplePipeline);
        Targets.Add(&UpsamplePipeline);
        Created.Add(CreateGraphicsPipeline(Spirv, "DownsampleMain", EVertexInput::None, LightFormat, VK_FORMAT_UNDEFINED, EBlend::None, "Bloom down"));
        Created.Add(CreateGraphicsPipeline(Spirv, "UpsampleMain", EVertexInput::None, LightFormat, VK_FORMAT_UNDEFINED, EBlend::Add, "Bloom up"));
    }
    else if (Name == "Cull")
    {
        Targets.Add(&CullPipeline);
        Created.Add(CreateComputePipeline(Spirv, "CullMain", "Culling"));
    }
    else if (Name == "Exposure")
    {
        Targets.Add(&ExposurePipeline);
        Created.Add(CreateComputePipeline(Spirv, "MeasureMain", "Exposure"));
    }
    else if (Name == "Probe")
    {
        Targets.Add(&ProbePipeline);
        Created.Add(CreateComputePipeline(Spirv, "ProbeMain", "Probe"));
    }
    else
    {
        return false;
    }

    // All of the file's pipelines change, or none
    const VkDevice Handle = Device.GetDevice();
    OutResult = {};
    for (const TResult<VkPipeline>& Result : Created)
    {
        if (Result.IsError())
        {
            OutResult = Result.GetError();
        }
    }
    if (OutResult.IsError())
    {
        for (const TResult<VkPipeline>& Result : Created)
        {
            if (Result.IsOk())
            {
                vkDestroyPipeline(Handle, Result.GetValue(), nullptr);
            }
        }
        return true;
    }
    vkDeviceWaitIdle(Handle);
    for (int32 Index = 0; Index < Targets.Num(); ++Index)
    {
        vkDestroyPipeline(Handle, *Targets[Index], nullptr);
        *Targets[Index] = Created[Index].GetValue();
    }
    return true;
}

TResult<void> MVulkanScene::CreatePipelines()
{
    const VkDevice Handle = Device.GetDevice();
    const VkDescriptorSetLayout TextureLayout = Device.GetTextureLayout();
    const VkPushConstantRange GraphicsConstants{.stageFlags = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT, .offset = 0, .size = PushConstantBytes};
    const VkPipelineLayoutCreateInfo GraphicsInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &TextureLayout, .pushConstantRangeCount = 1, .pPushConstantRanges = &GraphicsConstants};
    const VkPushConstantRange ComputeConstants{.stageFlags = VK_SHADER_STAGE_COMPUTE_BIT, .offset = 0, .size = PushConstantBytes};
    const VkPipelineLayoutCreateInfo ComputeInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &TextureLayout, .pushConstantRangeCount = 1, .pPushConstantRanges = &ComputeConstants};
    if (vkCreatePipelineLayout(Handle, &GraphicsInfo, nullptr, &GraphicsLayout) != VK_SUCCESS || vkCreatePipelineLayout(Handle, &ComputeInfo, nullptr, &ComputeLayout) != VK_SUCCESS)
    {
        return MakeError("Cannot create the 3D pipelines' layouts.");
    }
    static_assert(sizeof(FShadowConstants) <= PushConstantBytes && sizeof(FCullConstants) <= PushConstantBytes && sizeof(FExposureConstants) <= PushConstantBytes, "Push constants fit the layouts");

    // Each shader file makes its pipelines as a reload would
    struct FShader final
    {
        /** The file's name */
        FStringView Name;

        /** Its SPIR-V */
        TArrayView<const uint32> Spirv;
    };
    const FShader Shaders[] = {
        {"Mesh", MeshSpirv},
        {"Shadow", ShadowSpirv},
        {"Tonemap", TonemapSpirv},
        {"Bloom", BloomSpirv},
        {"Cull", CullSpirv},
        {"Exposure", ExposureSpirv},
        {"Probe", ProbeSpirv},
    };
    for (const FShader& Shader : Shaders)
    {
        TResult<void> Result;
        (void)ReloadShader(Shader.Name, Shader.Spirv, Result);
        if (Result.IsError())
        {
            return Result;
        }
    }
    return {};
}

VkShaderModule MVulkanScene::CreateModule(TArrayView<const uint32> Spirv) const
{
    const VkShaderModuleCreateInfo Info{.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = static_cast<size_t>(Spirv.Num()) * sizeof(uint32), .pCode = Spirv.GetData()};
    VkShaderModule Module = VK_NULL_HANDLE;
    if (vkCreateShaderModule(Device.GetDevice(), &Info, nullptr, &Module) != VK_SUCCESS)
    {
        return VK_NULL_HANDLE;
    }
    return Module;
}

TResult<VkPipeline> MVulkanScene::CreateGraphicsPipeline(TArrayView<const uint32> Spirv, const char* Fragment, EVertexInput Input, VkFormat Color, VkFormat Depth, EBlend Blend, FStringView Label)
{
    const VkShaderModule Module = CreateModule(Spirv);
    if (Module == VK_NULL_HANDLE)
    {
        return MakeError("Cannot load the shader of the pipeline '{}'.", Label);
    }
    const VkPipelineShaderStageCreateInfo Stages[] = {
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = Module, .pName = "VertexMain"},
        {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = Module, .pName = Fragment},
    };

    // A mesh's vertex: position, normal and texture point; the position alone for depth
    const VkVertexInputBindingDescription Binding{.binding = 0, .stride = sizeof(FMeshVertex), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX};
    const VkVertexInputAttributeDescription Attributes[] = {
        {.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(FMeshVertex, Position)},
        {.location = 1, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(FMeshVertex, Normal)},
        {.location = 2, .binding = 0, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(FMeshVertex, TextureCoordinate)},
    };
    uint32 AttributeCount = 0;
    if (Input == EVertexInput::Mesh)
    {
        AttributeCount = 3;
    }
    else if (Input == EVertexInput::Position)
    {
        AttributeCount = 1;
    }
    const VkPipelineVertexInputStateCreateInfo VertexInput{
        .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
        .vertexBindingDescriptionCount = Input == EVertexInput::None ? 0u : 1u,
        .pVertexBindingDescriptions = &Binding,
        .vertexAttributeDescriptionCount = AttributeCount,
        .pVertexAttributeDescriptions = Attributes,
    };
    const VkPipelineInputAssemblyStateCreateInfo Assembly{.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
    const VkPipelineViewportStateCreateInfo ViewportState{.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};

    // Both sides drawn: the mesh shader turns the normal of a back face around. Turning glTF into the
    // engine's axes mirrors it, and the view mirrors it again, so a glTF front face stays counterclockwise
    const VkPipelineRasterizationStateCreateInfo Rasterization{.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .polygonMode = VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE, .lineWidth = 1.0f};
    const VkPipelineMultisampleStateCreateInfo Multisample{.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};

    // Nearer is larger: depth is reversed
    const VkPipelineDepthStencilStateCreateInfo DepthState{.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, .depthTestEnable = Depth != VK_FORMAT_UNDEFINED, .depthWriteEnable = Depth != VK_FORMAT_UNDEFINED, .depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL};
    VkPipelineColorBlendAttachmentState Blending{.blendEnable = Blend != EBlend::None, .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT};
    if (Blend != EBlend::None)
    {
        Blending.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
        Blending.dstColorBlendFactor = Blend == EBlend::Over ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
        Blending.colorBlendOp = VK_BLEND_OP_ADD;
        Blending.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
        Blending.dstAlphaBlendFactor = Blend == EBlend::Over ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
        Blending.alphaBlendOp = VK_BLEND_OP_ADD;
    }
    const bool bColor = Color != VK_FORMAT_UNDEFINED;
    const VkPipelineColorBlendStateCreateInfo BlendState{.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = bColor ? 1u : 0u, .pAttachments = &Blending};
    const VkDynamicState DynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR};
    const VkPipelineDynamicStateCreateInfo Dynamic{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = 2, .pDynamicStates = DynamicStates};
    const VkPipelineRenderingCreateInfo RenderingInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = bColor ? 1u : 0u, .pColorAttachmentFormats = &Color, .depthAttachmentFormat = Depth};
    const VkGraphicsPipelineCreateInfo PipelineInfo{
        .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
        .pNext = &RenderingInfo,
        .stageCount = Fragment != nullptr ? 2u : 1u,
        .pStages = Stages,
        .pVertexInputState = &VertexInput,
        .pInputAssemblyState = &Assembly,
        .pViewportState = &ViewportState,
        .pRasterizationState = &Rasterization,
        .pMultisampleState = &Multisample,
        .pDepthStencilState = &DepthState,
        .pColorBlendState = &BlendState,
        .pDynamicState = &Dynamic,
        .layout = GraphicsLayout,
    };
    VkPipeline Pipeline = VK_NULL_HANDLE;
    const VkResult Result = vkCreateGraphicsPipelines(Device.GetDevice(), VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Pipeline);
    vkDestroyShaderModule(Device.GetDevice(), Module, nullptr);
    if (Result != VK_SUCCESS)
    {
        return MakeError("Cannot create the pipeline '{}': Vulkan error {}.", Label, static_cast<int32>(Result));
    }
    Device.SetName(VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<uint64>(Pipeline), Label);
    return Pipeline;
}

TResult<VkPipeline> MVulkanScene::CreateComputePipeline(TArrayView<const uint32> Spirv, const char* Entry, FStringView Label)
{
    const VkShaderModule Module = CreateModule(Spirv);
    if (Module == VK_NULL_HANDLE)
    {
        return MakeError("Cannot load the shader of the pipeline '{}'.", Label);
    }
    const VkComputePipelineCreateInfo PipelineInfo{
        .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
        .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = Module, .pName = Entry},
        .layout = ComputeLayout,
    };
    VkPipeline Pipeline = VK_NULL_HANDLE;
    const VkResult Result = vkCreateComputePipelines(Device.GetDevice(), VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Pipeline);
    vkDestroyShaderModule(Device.GetDevice(), Module, nullptr);
    if (Result != VK_SUCCESS)
    {
        return MakeError("Cannot create the pipeline '{}': Vulkan error {}.", Label, static_cast<int32>(Result));
    }
    Device.SetName(VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<uint64>(Pipeline), Label);
    return Pipeline;
}

MVulkanScene::FViewTargets& MVulkanScene::FindTargets(const void* Key, VkExtent2D Size)
{
    FViewTargets& Targets = Views.FindOrAdd(reinterpret_cast<uint64>(Key));
    if (!Targets.Exposure.IsValid())
    {
        // The first exposure, until the first measure: a sunny day's
        TResult<TUniquePtr<FVulkanBuffer>> Exposure = Device.CreateBuffer(sizeof(FExposureState), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Exposure");
        ENGINE_CHECKF(Exposure.IsOk(), "{}", Exposure.GetError().Message);
        Targets.Exposure = Exposure.StealValue();
        const FExposureState Initial{.Ev100 = 15.0f, .Exposure = 1.0f / (1.2f * 32768.0f), .Scale = 1.0f, .Measured = 0.0f};
        const TResult<void> Uploaded = Device.Upload(*Targets.Exposure, TArrayView<const uint8>(reinterpret_cast<const uint8*>(&Initial), sizeof(Initial)));
        ENGINE_CHECKF(Uploaded.IsOk(), "{}", Uploaded.GetError().Message);
        for (int32 Slot = 0; Slot < 2; ++Slot)
        {
            TResult<TUniquePtr<FVulkanBuffer>> Constants = Device.CreateBuffer(sizeof(FSceneConstants), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Scene constants");
            TResult<TUniquePtr<FVulkanBuffer>> CullViews = Device.CreateBuffer(sizeof(FCullView) * MaxViews, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Culling views");
            TResult<TUniquePtr<FVulkanBuffer>> Probe = Device.CreateReadBackBuffer(sizeof(FProbeResult), "Light probe");
            ENGINE_CHECKF(Constants.IsOk() && CullViews.IsOk() && Probe.IsOk(), "Cannot create the buffers of a 3D scene.");
            Targets.Constants[Slot] = Constants.StealValue();
            Targets.CullViews[Slot] = CullViews.StealValue();
            Targets.ProbeResults[Slot] = Probe.StealValue();
        }
    }
    if (!Targets.Light.IsValid() || Targets.Light->Extent.width != Size.width || Targets.Light->Extent.height != Size.height)
    {
        Device.ReleaseLater(MoveTemp(Targets.Light));
        Device.ReleaseLater(MoveTemp(Targets.Depth));
        TResult<TUniquePtr<FVulkanImage>> Light = Device.CreateImage(Size.width, Size.height, LightFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Scene light");
        TResult<TUniquePtr<FVulkanImage>> Depth = Device.CreateImage(Size.width, Size.height, DepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT, "Scene depth");
        ENGINE_CHECKF(Light.IsOk() && Depth.IsOk(), "Cannot create the images of a 3D scene.");
        Targets.Light = Light.StealValue();
        Targets.Depth = Depth.StealValue();
        Device.AddTexture(*Targets.Light);
    }
    return Targets;
}

void MVulkanScene::ReserveShadowMap(FViewTargets& Targets, uint32 Width, uint32 Height)
{
    if (Targets.ShadowMap.IsValid() && Targets.ShadowMap->Extent.width == Width && Targets.ShadowMap->Extent.height == Height)
    {
        return;
    }
    Device.ReleaseLater(MoveTemp(Targets.ShadowMap));
    TResult<TUniquePtr<FVulkanImage>> Map = Device.CreateImage(Width, Height, DepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Shadow map");
    ENGINE_CHECKF(Map.IsOk(), "{}", Map.GetError().Message);
    Targets.ShadowMap = Map.StealValue();
    Device.AddTexture(*Targets.ShadowMap);
}

void MVulkanScene::ReserveBloom(FViewTargets& Targets)
{
    // Halving until the smaller side would fall below the smallest the chain keeps
    const VkExtent2D Size = Targets.Light->Extent;
    int32 Count = 0;
    while (Count < MaxBloomLevels && (FMath::Min(Size.width, Size.height) >> (Count + 1)) >= SmallestBloomSide)
    {
        ++Count;
    }
    const bool bFits = Targets.Bloom.Num() == Count && (Count == 0 || (Targets.Bloom[0]->Extent.width == FMath::Max(Size.width >> 1, 1u) && Targets.Bloom[0]->Extent.height == FMath::Max(Size.height >> 1, 1u)));
    if (bFits)
    {
        return;
    }
    for (TUniquePtr<FVulkanImage>& Level : Targets.Bloom)
    {
        Device.ReleaseLater(MoveTemp(Level));
    }
    Targets.Bloom.Clear();
    for (int32 Level = 0; Level < Count; ++Level)
    {
        TResult<TUniquePtr<FVulkanImage>> Image = Device.CreateImage(FMath::Max(Size.width >> (Level + 1), 1u), FMath::Max(Size.height >> (Level + 1), 1u), LightFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Bloom");
        ENGINE_CHECKF(Image.IsOk(), "{}", Image.GetError().Message);
        Targets.Bloom.Add(Image.StealValue());
        Device.AddTexture(*Targets.Bloom.Last());
    }
}

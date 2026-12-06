#include "Rendering/Vulkan/MVulkanScene.h"

#include "Meshes/Data/FMeshData.h"
#include "Rendering/Data/FDrawList.h"
#include "Rendering/Library/FLightCulling.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/Library/FShaderLayout.h"
#include "Rendering/Library/FShadowCascades.h"
#include "Rendering/MRenderer.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
#include "Rendering/Vulkan/MVulkanDevice.h"
#include "Rendering/Vulkan/MVulkanFrames.h"

#include "Shaders/Bloom.layout.h"
#include "Shaders/Bloom.spv.h"
#include "Shaders/Cull.layout.h"
#include "Shaders/Cull.spv.h"
#include "Shaders/Hzb.layout.h"
#include "Shaders/Hzb.spv.h"
#include "Shaders/Exposure.layout.h"
#include "Shaders/Exposure.spv.h"
#include "Shaders/Mesh.layout.h"
#include "Shaders/Mesh.spv.h"
#include "Shaders/Probe.layout.h"
#include "Shaders/Probe.spv.h"
#include "Shaders/Shadow.layout.h"
#include "Shaders/Shadow.spv.h"
#include "Shaders/Shapes.layout.h"
#include "Shaders/Shapes.spv.h"
#include "Shaders/Tonemap.layout.h"
#include "Shaders/Tonemap.spv.h"

#include <cmath>
#include <cstddef>
#include <cstring>

static constexpr FLogCategory LogVulkanScene{"Vulkan"};

// Frames a view may go undrawn, or its kept shadow map unused, before they are released
static constexpr uint64 UnusedFrames = 120;

// A cached shadow map whose key changed twice within this many seconds is drawn fresh each frame instead
static constexpr float SteadyKeySeconds = 1.0f;

// The most cascades the sun's shadows have, and the views culling sees: the camera's, each cascade's, then the moving casters drawn over the kept cascade
static constexpr int32 MaxCascades = 4;
static constexpr int32 MaxViews = 2 + MaxCascades;

// The most images in the bloom chain, and the smallest side an image of it may have, in pixels
static constexpr int32 MaxBloomLevels = 7;
static constexpr uint32 SmallestBloomSide = 8;

// The bytes of push constants the pipeline layout takes, and the stages that read them
static constexpr uint32 PushConstantBytes = 128;
static constexpr VkShaderStageFlags PushStages = VK_SHADER_STAGE_VERTEX_BIT | VK_SHADER_STAGE_FRAGMENT_BIT | VK_SHADER_STAGE_COMPUTE_BIT;

// One cascade of the sun's shadow map as the mesh shader reads it
struct FCascadeConstants final
{
    /** Eye-relative world space to the cascade's clip space, by column */
    float ViewProjection[16];

    /** Where its tile lies in its map: offset, then size, as shares of the map */
    float Tile[4];

    /** Centimeters across one texel, depth per centimeter along the light, one texel as a share of the tile */
    float TexelSize;
    float DepthPerCentimeter;
    float TileTexel;

    /** Its map's texture index */
    uint32 TextureIndex;

    /** For the kept cascade, the regions of its map drawn again this frame: bit Row * 8 + Column, from the map's top-left, low word first */
    uint32 RedrawnRegions[2];

    /** 1 for the kept cascade, whose still casters are drawn only where they changed */
    uint32 Kept;

    /** How far along the view it reaches, in centimeters; with perspective, a point past it takes a later cascade */
    float SplitDistance;
};
static_assert(sizeof(FCascadeConstants) == 112, "The mesh shader reads 112 bytes per cascade");

// The scene's constants as the mesh shader reads them
struct FSceneConstants final
{
    /** World to clip space, by column */
    float ViewProjection[16];

    /** The eye, then the sun's direction and the sun's light, each padded to four floats */
    float Eye[4];
    float SunDirection[4];
    float SunLight[4];

    /** The light from all around, in nits: the sky's above the horizon, then the ground's below, each padded to four floats. Each is the light a diffuse surface facing straight up (or down) receives, divided by pi */
    float AmbientSky[4];
    float AmbientGround[4];

    /** The sun's shadow cascades, nearest first */
    FCascadeConstants Cascades[MaxCascades];

    /** Which way the eye looks, and how many cascades there are */
    float ViewForward[3];
    uint32 CascadeCount;

    /** How far shadows reach in centimeters, and the biases in texels */
    float ShadowDistance;
    float DepthBias;
    float NormalBias;

    /** 1 for a view without perspective */
    uint32 Orthographic;

    /** How many point and spot lights the view draws, and the view mode, numbered as ESceneViewMode */
    uint32 LightCount;
    uint32 ViewMode;
    uint32 Unused[2];

    /** The colors the debug entry point draws with, in display space */
    float Ramp[8][4];

    /** Those lights, nearest the eye first */
    FDrawLight Lights[FLightCulling::MaxLights];
};
static_assert(sizeof(FSceneConstants) == 2304, "The mesh shader reads 2304 bytes of scene constants");

// What the mesh shader gets
struct FMeshConstants final
{
    /** Where the scene's constants, the exposure, the primitives, the sections and the visible lists are */
    VkDeviceAddress Scene;
    VkDeviceAddress Exposure;
    VkDeviceAddress Primitives;
    VkDeviceAddress Sections;
    VkDeviceAddress Visible;

    /** Where every mesh's materials are */
    VkDeviceAddress Materials;

    /** The eye, relative to the world's origin, and the frame's number */
    float Eye[3];
    uint32 Frame;

    /** 2 while drawing what occlusion culling's second pass found, else 0 or 1 */
    uint32 Pass;
    uint32 Unused;
};

// What the shadow shader gets
struct FShadowConstants final
{
    /** Eye-relative world space to the cascade's clip space, by column */
    float ViewProjection[16];

    /** The eye, relative to the world's origin */
    float Eye[3];
    uint32 Unused;

    /** Where the primitives, the sections, the visible lists and the materials are */
    VkDeviceAddress Primitives;
    VkDeviceAddress Sections;
    VkDeviceAddress Visible;
    VkDeviceAddress Materials;
};

// One view as the culling shader reads it
struct FCullView final
{
    /** Its planes, pointing in */
    float Planes[12][4];

    /** Only primitives whose flags, masked by FlagMask, equal FlagMatch count */
    uint32 FlagMask;

    /** Casters with a smaller bounding radius are skipped, in centimeters */
    float MinRadius;

    /** How far a simpler level of detail may stray, in centimeters: LodBase plus LodPerDistance for each centimeter away from the eye */
    float LodBase;
    float LodPerDistance;

    /** How many of Planes it tests */
    uint32 PlaneCount;

    /** The flags FlagMask must leave */
    uint32 FlagMatch;
    uint32 Unused[2];
};
static_assert(sizeof(FCullView) == 224, "The culling shader reads 224 bytes per view");

// One indirect indexed draw, as the GPU reads it, and the run of draws it is issued in
struct FDrawCommand final
{
    /** The draw, as indirect drawing reads it */
    uint32 IndexCount;
    uint32 InstanceCount;
    uint32 FirstIndex;
    int32 VertexOffset;
    uint32 FirstInstance;

    /** The draw that starts its run, counted within its view */
    uint32 RunStart;

    /** On a run's first draw: how many of the run's draws the GPU issues, up to the last with an instance; culling raises it from 0 */
    uint32 DrawCount;
    uint32 Unused;
};
static_assert(sizeof(FDrawCommand) == 32, "The culling shader reads 32 bytes per draw");

// One batch as the culling shader reads it
struct FBatchDraw final
{
    /** Its draw, counted within a view */
    uint32 Draw;

    /** How far its level of detail strays from the full mesh at most, and how far the next simpler level does, in centimeters of the mesh's own space */
    float LodError;
    float NextLodError;
    uint32 Unused;
};
static_assert(sizeof(FBatchDraw) == 16, "The culling shader reads 16 bytes per batch");

// What the culling shader gets
struct FCullConstants final
{
    /** Where the primitives, the sections, the draws, the visible lists and the views are */
    VkDeviceAddress Primitives;
    VkDeviceAddress Sections;
    VkDeviceAddress Commands;
    VkDeviceAddress Visible;
    VkDeviceAddress Views;

    /** Where each batch's FBatchDraw is */
    VkDeviceAddress Draws;

    /** Where culling counts what it lets through, as FCullCounts; zero for no count */
    VkDeviceAddress Counts;

    /** How many section records there are, free ones too, and how many draws each view has */
    uint32 Count;
    uint32 BatchCount;

    /** The eye, relative to the world's origin */
    float Eye[3];

    /** 0 to cull every view once; 1 for occlusion culling's first pass, 2 for its second, which culls only the camera */
    uint32 Pass;

    /** Where FOcclusion is; zero without occlusion culling */
    VkDeviceAddress Occlusion;
};

// What the second pass of occlusion culling tests against
struct FOcclusion final
{
    /** Eye-relative world space to the camera's clip space when the pyramid was drawn, by column */
    float ViewProjection[16];

    /** The eye the pyramid was drawn from, relative to the world's origin */
    float Eye[3];

    /** How many levels the pyramid has */
    uint32 LevelCount;

    /** The size of the view, in pixels */
    uint32 Size[2];

    /** The view the second pass writes its draws into */
    uint32 SecondView;
    uint32 Unused;

    /** Where each level starts in the pyramid, in floats */
    uint32 LevelStarts[16];

    /** The pyramid, and by primitive whether the camera saw it last frame and where this frame's answers go */
    VkDeviceAddress Pyramid;
    VkDeviceAddress LastSeen;
    VkDeviceAddress Seen;
};

// What the depth pyramid shader gets
struct FHzbConstants final
{
    /** The pyramid, all its levels one after another */
    VkDeviceAddress Pyramid;

    /** The size of what is read, and of the level written */
    uint32 SourceSize[2];
    uint32 TargetSize[2];

    /** Where the level read and the level written start in the pyramid */
    uint32 SourceStart;
    uint32 TargetStart;

    /** The depth image read for the first level, and 1 to read it rather than the level before */
    uint32 DepthTexture;
    uint32 FromDepth;
};

// What culling counts, for Insights
struct FCullCounts final
{
    /** The instances the camera sees */
    uint32 VisibleInstances;

    /** The triangles of what the camera sees, and of what the shadow cascades see */
    uint32 Triangles;
    uint32 ShadowTriangles;

    /** The shadow cascades' draws that have an instance */
    uint32 ShadowDraws;

    /** The sections inside the camera's view, not drawn by the first pass, that the depth pyramid hides */
    uint32 Occluded;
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

    /** 0 for the lit scene, 1 for false color, 2 for the colors as they are, 3 for colors already in display space */
    uint32 ViewMode;
};

// What the shapes shader gets
struct FShapeConstants final
{
    /** Eye-relative world space to clip space, by column */
    float ViewProjection[16];

    /** Which way is right and up for the eye, each padded to four floats */
    float Right[4];
    float Up[4];

    /** Where the shapes are */
    VkDeviceAddress Shapes;

    /** The part of the target the scene covers, in pixels */
    float ViewportPosition[2];
    float ViewportSize[2];

    /** The scene's depth image, and 1 for a view without perspective */
    uint32 DepthTexture;
    uint32 Orthographic;
};
static_assert(sizeof(FShapeConstants) == 128, "The shapes shader reads 128 bytes of push constants");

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

// The tonemap's ways of showing the image
static constexpr uint32 TonemapLit = 0;
static constexpr uint32 TonemapFalseColor = 1;
static constexpr uint32 TonemapRaw = 2;
static constexpr uint32 TonemapDisplay = 3;

// Each struct above places its fields where the shaders that read it do
static_assert(FShaderLayout::Matches<FSceneConstants>(MeshLayout, "FSceneConstants"), "FSceneConstants differs from the mesh shader's");
static_assert(FShaderLayout::Matches<FCascadeConstants>(MeshLayout, "FCascade"), "FCascadeConstants differs from the mesh shader's FCascade");
static_assert(FShaderLayout::Matches<MInstanceScene::FPrimitive>(MeshLayout, "FPrimitive"), "FPrimitive differs from the mesh shader's");
static_assert(FShaderLayout::Matches<MInstanceScene::FSection>(MeshLayout, "FSection"), "FSection differs from the mesh shader's");
static_assert(FShaderLayout::Matches<FDrawLight>(MeshLayout, "FLight"), "FDrawLight differs from the mesh shader's FLight");
static_assert(FShaderLayout::Matches<FExposureState>(MeshLayout, "FExposure"), "FExposureState differs from the mesh shader's FExposure");
static_assert(FShaderLayout::Matches<FMeshConstants>(MeshLayout, "FMeshConstants"), "FMeshConstants differs from the mesh shader's");
static_assert(FShaderLayout::Matches<FGpuMaterial>(MeshLayout, "FMaterial"), "FGpuMaterial differs from the mesh shader's FMaterial");
static_assert(FShaderLayout::Matches<MInstanceScene::FPrimitive>(CullLayout, "FPrimitive"), "FPrimitive differs from the culling shader's");
static_assert(FShaderLayout::Matches<MInstanceScene::FSection>(CullLayout, "FSection"), "FSection differs from the culling shader's");
static_assert(FShaderLayout::Matches<FCullView>(CullLayout, "FCullView"), "FCullView differs from the culling shader's");
static_assert(FShaderLayout::Matches<FDrawCommand>(CullLayout, "FDrawCommand"), "FDrawCommand differs from the culling shader's");
static_assert(FShaderLayout::Matches<FCullCounts>(CullLayout, "FCullCounts"), "FCullCounts differs from the culling shader's");
static_assert(FShaderLayout::Matches<FBatchDraw>(CullLayout, "FBatchDraw"), "FBatchDraw differs from the culling shader's");
static_assert(FShaderLayout::Matches<FCullConstants>(CullLayout, "FCullConstants"), "FCullConstants differs from the culling shader's");
static_assert(FShaderLayout::Matches<FOcclusion>(CullLayout, "FOcclusion"), "FOcclusion differs from the culling shader's");
static_assert(FShaderLayout::Matches<FHzbConstants>(HzbLayout, "FHzbConstants"), "FHzbConstants differs from the depth pyramid shader's");
static_assert(FShaderLayout::Matches<MInstanceScene::FPrimitive>(ShadowLayout, "FPrimitive"), "FPrimitive differs from the shadow shader's");
static_assert(FShaderLayout::Matches<MInstanceScene::FSection>(ShadowLayout, "FSection"), "FSection differs from the shadow shader's");
static_assert(FShaderLayout::Matches<FShadowConstants>(ShadowLayout, "FShadowConstants"), "FShadowConstants differs from the shadow shader's");
static_assert(FShaderLayout::Matches<FGpuMaterial>(ShadowLayout, "FMaterial"), "FGpuMaterial differs from the shadow shader's FMaterial");
static_assert(FShaderLayout::Matches<FTonemapConstants>(TonemapLayout, "FTonemapConstants"), "FTonemapConstants differs from the tonemap shader's");
static_assert(FShaderLayout::Matches<FBloomConstants>(BloomLayout, "FBloomConstants"), "FBloomConstants differs from the bloom shaders'");
static_assert(FShaderLayout::Matches<FExposureConstants>(ExposureLayout, "FExposureConstants"), "FExposureConstants differs from the exposure shader's");
static_assert(FShaderLayout::Matches<FProbeConstants>(ProbeLayout, "FProbeConstants"), "FProbeConstants differs from the probe shader's");
static_assert(FShaderLayout::Matches<FProbeResult>(ProbeLayout, "FProbeResult"), "FProbeResult differs from the probe shader's");
static_assert(FShaderLayout::Matches<FShapeConstants>(ShapesLayout, "FShapeConstants"), "FShapeConstants differs from the shapes shader's");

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
    for (auto& [Key, State] : Views)
    {
        ReleaseView(State);
    }
    for (auto& [Key, Set] : Images)
    {
        ReleaseImages(Set);
    }
    for (auto& [Key, Gpu] : GpuScenes)
    {
        ReleaseGpuScene(Gpu);
    }
    Device.ReleaseLater(MoveTemp(ShadowMap));
    for (const FPipeline& Pipeline : Pipelines)
    {
        vkDestroyPipeline(Handle, Pipeline.Handle, nullptr);
    }
    vkDestroyPipelineLayout(Handle, Layout, nullptr);
}

void MVulkanScene::Record(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, uint64 ViewKey, uint64 TargetSerial, uint64 Frame)
{
    const VkExtent2D Size{static_cast<uint32>(FMath::Max(Scene.ViewportSize.X, 1.0f)), static_cast<uint32>(FMath::Max(Scene.ViewportSize.Y, 1.0f))};
    FViewState& State = FindView(ViewKey, TargetSerial);
    State.LastFrame = Frame;
    FSceneImages& Set = FindImages(Size, Frame);
    const int32 Slot = static_cast<int32>(Frame % 2);
    const FSceneView& View = Scene.View;

    // The placed meshes' changes, sent once a frame however many views draw them
    MInstanceScene& Instances = *Scene.Instances;
    const FGpuScene& Gpu = Upload(Commands, Instances, Frame);

    // A scene with nothing to light skips shadows, light, exposure and bloom: it only clears its depth for its shapes, and its exposure holds still
    State.ProbePixels[Slot].Reset();
    if (IsEmpty(Scene))
    {
        State.Kept = {};
        State.bSeenValid = false;
        UploadShapes(Scene.Shapes, State, Slot);
        if (State.ShapeCount[Slot] == 0)
        {
            return;
        }
        Frames.BeginZone(Commands, "GPU.Scene");
        const FGpuAccess Cleared[] = {{.Image = Set.Depth.Get(), .Use = EGpuUse::DepthTarget}};
        FVulkanBarriers::Use(Commands, Frame, Cleared);
        const VkRenderingAttachmentInfo ClearedDepth{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = Set.Depth->View,
            .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
            .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = {.depthStencil = {0.0f, 0}},
        };
        const VkRenderingInfo DepthOnly{.sType = VK_STRUCTURE_TYPE_RENDERING_INFO, .renderArea = {{0, 0}, Size}, .layerCount = 1, .pDepthAttachment = &ClearedDepth};
        vkCmdBeginRendering(Commands, &DepthOnly);
        vkCmdEndRendering(Commands);
        const FGpuAccess Read[] = {{.Image = Set.Depth.Get(), .Use = EGpuUse::ShaderRead}};
        FVulkanBarriers::Use(Commands, Frame, Read);
        Frames.EndZone(Commands);
        return;
    }

    // The sun's cascades, each a tile of the shared map: two across, then two down. Only drawn when something casts
    const bool bCasters = Instances.GetCasterCount() > 0;
    const float Aspect = static_cast<float>(Size.width) / static_cast<float>(Size.height);

    // The farthest cascade is kept over frames, unless its key changed twice within a short time, as when the sun keeps turning or the eye travels fast
    const FShadowCascade Key = bCasters ? FShadowCascades::BuildCached(View, Aspect) : FShadowCascade();
    State.SinceKeyChange += Scene.DeltaTime;
    if (Key.bCached && !FShadowCascades::HasSameKey(Key, State.LastKey))
    {
        State.BetweenKeyChanges = State.SinceKeyChange;
        State.SinceKeyChange = 0.0f;
        State.LastKey = Key;
    }
    bool bCacheFar = Scene.bShadowCache && Key.bCached && !State.bCachedMapFailed && (State.BetweenKeyChanges > SteadyKeySeconds || State.SinceKeyChange > SteadyKeySeconds);
    const int32 Resolution = FMath::Clamp(View.Shadows.Resolution, 256, 4096);

    // The cached cascade's still casters have a map of their own, kept over frames, and the cascade is drawn fresh each frame when there is no memory for it
    if (bCacheFar && (!State.CachedMap.IsValid() || State.CachedMap->Extent.width != static_cast<uint32>(Resolution)))
    {
        Device.ReleaseLater(MoveTemp(State.CachedMap));
        State.Kept = {};
        TResult<TUniquePtr<FVulkanImage>> Map = Device.CreateImage(static_cast<uint32>(Resolution), static_cast<uint32>(Resolution), DepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_TRANSFER_SRC_BIT, "Cached shadow map");
        if (Map.IsOk())
        {
            State.CachedMap = Map.StealValue();
        }
        else
        {
            FLog::Warning(LogVulkanScene, "A view draws its farthest shadow cascade every frame, as there is no GPU memory to keep it. {}", Map.GetError().Message);
            State.bCachedMapFailed = true;
            bCacheFar = false;
        }
    }
    if (bCacheFar)
    {
        State.CachedFrame = Frame;
    }
    else
    {
        // A map not used for a while gives its memory back
        State.Kept = {};
        if (State.CachedMap.IsValid() && State.CachedFrame + UnusedFrames < Frame)
        {
            Device.ReleaseLater(MoveTemp(State.CachedMap));
        }
    }

    // Every cascade is a tile of the shared map: the others are drawn into it, and the cached one copied in from its own map
    const TArray<FShadowCascade> Cascades = bCasters ? FShadowCascades::Build(View, Aspect, bCacheFar) : TArray<FShadowCascade>();
    const int32 CascadeCount = FMath::Min(Cascades.Num(), MaxCascades);
    const int32 SharedCount = CascadeCount - (bCacheFar ? 1 : 0);
    if (CascadeCount > 0)
    {
        ReserveShadowMap(Resolution);
    }

    // The scene's constants, written where this frame's GPU work reads them
    FSceneConstants Constants{};
    std::memcpy(Constants.ViewProjection, Scene.ViewProjection.M, sizeof(Constants.ViewProjection));
    const FVector Sun = FShadowCascades::GetSunDirection(View, bCacheFar);
    const FVector Forward = View.Rotation.RotateVector(FVector::Forward());
    const float SunDirection[4] = {Sun.X, Sun.Y, Sun.Z, 0.0f};
    const float SunLight[4] = {View.SunLight.R, View.SunLight.G, View.SunLight.B, 0.0f};
    const float ViewForward[3] = {Forward.X, Forward.Y, Forward.Z};
    std::memcpy(Constants.SunDirection, SunDirection, sizeof(SunDirection));
    std::memcpy(Constants.SunLight, SunLight, sizeof(SunLight));
    MakeAmbient(View, Constants.AmbientSky, Constants.AmbientGround);
    std::memcpy(Constants.ViewForward, ViewForward, sizeof(ViewForward));
    Constants.CascadeCount = static_cast<uint32>(CascadeCount);
    Constants.ShadowDistance = View.Shadows.Distance;
    Constants.DepthBias = View.Shadows.DepthBias;
    Constants.NormalBias = View.Shadows.NormalBias;
    Constants.Orthographic = View.Projection == ECameraProjection::Perspective ? 0u : 1u;
    Constants.ViewMode = static_cast<uint32>(View.ViewMode);
    const TArrayView<const FColor> Ramp = FRenderViews::GetRamp(View.ViewMode);
    for (int32 Index = 0; Index < FMath::Min(Ramp.Num(), 8); ++Index)
    {
        const float Color[4] = {Ramp[Index].R / 255.0f, Ramp[Index].G / 255.0f, Ramp[Index].B / 255.0f, Ramp[Index].A / 255.0f};
        std::memcpy(Constants.Ramp[Index], Color, sizeof(Color));
    }
    // The renderer already kept at most the budget; the bound only guards the fixed array
    const int32 LightCount = FMath::Min(Scene.Lights.Num(), FLightCulling::MaxLights);
    Constants.LightCount = static_cast<uint32>(LightCount);
    if (LightCount > 0)
    {
        std::memcpy(Constants.Lights, Scene.Lights.GetData(), static_cast<size_t>(LightCount) * sizeof(FDrawLight));
    }
    for (int32 Index = 0; Index < CascadeCount; ++Index)
    {
        // The shared map's tiles may be larger than this view's cascades, which then use the top-left part of each
        const float MapSide = static_cast<float>(ShadowMap->Extent.width);
        const VkOffset2D Origin = GetTileOrigin(Index, static_cast<int32>(ShadowMap->Extent.width) / 2);
        FCascadeConstants& Cascade = Constants.Cascades[Index];
        std::memcpy(Cascade.ViewProjection, Cascades[Index].ViewProjection.M, sizeof(Cascade.ViewProjection));
        const float Tile[4] = {static_cast<float>(Origin.x) / MapSide, static_cast<float>(Origin.y) / MapSide, static_cast<float>(Resolution) / MapSide, static_cast<float>(Resolution) / MapSide};
        std::memcpy(Cascade.Tile, Tile, sizeof(Tile));
        Cascade.TexelSize = Cascades[Index].TexelSize;
        Cascade.DepthPerCentimeter = 1.0f / FMath::Max(Cascades[Index].DepthRange, 1.0f);
        Cascade.TileTexel = 1.0f / static_cast<float>(Resolution);
        Cascade.TextureIndex = ShadowMap->TextureIndex;
        Cascade.Kept = Index >= SharedCount ? 1u : 0u;
        Cascade.SplitDistance = Cascades[Index].SplitDistance;
    }

    // The kept map's still casters allow one of its texels of level-of-detail error, kept within the depth bias so a caster never strays past what its own surface is lifted by
    const float KeptLodTexels = Scene.LodError > 0.0f ? FMath::Min(1.0f, View.Shadows.DepthBias) : 0.0f;

    // The cached map is drawn whole when its key or its allowed error changed or it is new; else only under the casters that changed, as one rectangle around those regions
    FShadowMapArea CachedArea;
    uint64 DrawnRegions = 0;
    if (bCacheFar)
    {
        const uint64 Changed = Instances.GetChangedRegions(State.Kept, Cascades[SharedCount], View.Eye, KeptLodTexels);
        CachedArea = FShadowCascades::GetRegionArea(Changed, Resolution, DrawnRegions);
        Constants.Cascades[SharedCount].RedrawnRegions[0] = static_cast<uint32>(DrawnRegions);
        Constants.Cascades[SharedCount].RedrawnRegions[1] = static_cast<uint32>(DrawnRegions >> 32);
    }
    State.Kept.Scene = Instances.GetSerial();
    State.Kept.Changes = Instances.GetChangeSerial();
    FVulkanBuffer& ConstantBuffer = *State.Constants[Slot];
    std::memcpy(ConstantBuffer.Mapped, &Constants, sizeof(Constants));
    vmaFlushAllocation(Device.GetAllocator(), ConstantBuffer.Allocation, 0, VK_WHOLE_SIZE);
    const int32 CachedRegions = std::popcount(DrawnRegions);
    const bool bDrawCached = CachedRegions > 0;
    const bool bWholeCached = CachedRegions == FShadowCascades::RegionCount;

    // The cached cascade's moving casters are drawn over its still ones each frame
    const bool bDrawMoving = bCacheFar && Instances.GetMovingCasterCount() > 0;

    // The draws, with a set for each shadow view: every cascade drawn each frame, then the cached one's still casters where its map is drawn again, then its moving ones;
    // with occlusion culling, last a set for the camera's second pass. Views without perspective cull without it
    const bool bPerspective = View.Projection == ECameraProjection::Perspective;
    const bool bOcclusion = Scene.bOcclusionCulling && bPerspective;
    const int32 ShadowViewCount = SharedCount + (bDrawCached ? 1 : 0) + (bDrawMoving ? 1 : 0);
    const int32 SecondView = 1 + ShadowViewCount;
    const TArray<MInstanceScene::FBatch> Batches = WriteDraws(Instances, State, Slot, SecondView + (bOcclusion ? 1 : 0), bOcclusion);
    const bool bTwoPasses = bOcclusion && !Batches.IsEmpty();
    FVulkanBuffer* const Counter = State.VisibleCounter.Get();
    FCullConstants Cull{};

    // Then culled on the GPU, for the camera and each cascade drawn: each view's draws show only the instances it sees
    Frames.BeginZone(Commands, "GPU.Scene");
    if (!Batches.IsEmpty())
    {
        Frames.BeginZone(Commands, "GPU.Culling");
        FCullView* const CullViews = static_cast<FCullView*>(State.CullViews[Slot]->Mapped);
        // The camera allows LodError pixels: with perspective a pixel grows with distance, without it is the same size everywhere. The cascades drawn each frame use
        // the camera's levels, so a mesh shadows itself at the level it shows
        const float PixelSize = MRenderer::GetShownSize(View, Scene.ViewportSize, 1.0f).Y / FMath::Max(Scene.ViewportSize.Y, 1.0f);
        const float CameraLodBase = bPerspective ? 0.0f : PixelSize * Scene.LodError;
        const float CameraLodPerDistance = bPerspective ? PixelSize * Scene.LodError : 0.0f;
        FCullView Camera{.FlagMask = 0, .MinRadius = 0.0f, .LodBase = CameraLodBase, .LodPerDistance = CameraLodPerDistance, .PlaneCount = 6, .FlagMatch = 0};
        float CameraPlanes[6][4];
        FRenderViews::GetCullPlanes(Scene.View, Scene.ViewProjection, CameraPlanes);
        std::memcpy(Camera.Planes, CameraPlanes, sizeof(CameraPlanes));
        CullViews[0] = Camera;
        for (int32 ShadowView = 0; ShadowView < ShadowViewCount; ++ShadowView)
        {
            // The views past the shared cascades are the cached one's: its still casters, kept in its map, and its moving ones
            const int32 Index = FMath::Min(ShadowView, SharedCount);
            const bool bMovingView = bDrawMoving && ShadowView == ShadowViewCount - 1;
            FCullView& Cascade = CullViews[1 + ShadowView];
            Cascade = Camera;
            Cascade.FlagMask = MInstanceScene::FlagCastsShadows | (Index == SharedCount ? MInstanceScene::FlagMovingLately : 0u);
            Cascade.FlagMatch = MInstanceScene::FlagCastsShadows | (bMovingView ? MInstanceScene::FlagMovingLately : 0u);
            Cascade.MinRadius = FShadowCascades::GetMinCasterRadius(Cascades[Index]);
            if ((Index < SharedCount || bMovingView) && bPerspective)
            {
                // A cascade drawn each frame, or the kept one's moving casters, shades only its part of the view and the part before it, which blends into it at its edges; its
                // casters lie in those parts swept toward the sun. The planes leave room for the filter and for surfaces moved along their normals
                FVector Corners[8];
                FShadowCascades::GetCasterSlice(View, Aspect, Cascades, Index, Corners);
                const float Margin = (static_cast<float>(FShadowCascades::EdgeTexels) + FMath::Max(View.Shadows.NormalBias, 0.0f)) * Cascades[Index].TexelSize;
                Cascade.PlaneCount = static_cast<uint32>(FShadowCascades::GetCasterPlanes(Corners, -Sun, Margin, Cascade.Planes));
            }
            else
            {
                // Casters between the sun and the box still cast, so the plane on the sun's side is left open. A part of the cached map sees only the casters of its rectangle
                const bool bPart = Index == SharedCount && !bMovingView && !bWholeCached;
                const FMatrix44 ViewProjection = bPart ? FShadowCascades::GetAreaViewProjection(Cascades[Index], CachedArea, Resolution) : Cascades[Index].ViewProjection;
                float Box[6][4];
                ViewProjection.GetViewPlanes(Box);
                const float Open[4] = {0.0f, 0.0f, 0.0f, 1.0f};
                std::memcpy(Box[4], Open, sizeof(Open));
                std::memcpy(Cascade.Planes, Box, sizeof(Box));
            }

            // The kept map outlives the camera's moves, so its still casters allow the same error everywhere in it; the moving ones are drawn each frame and use the camera's
            if (Index == SharedCount && !bMovingView)
            {
                Cascade.LodBase = KeptLodTexels * Cascades[Index].TexelSize;
                Cascade.LodPerDistance = 0.0f;
            }
        }
        vmaFlushAllocation(Device.GetAllocator(), State.CullViews[Slot]->Allocation, 0, VK_WHOLE_SIZE);
        // The camera's count starts at zero in GPU memory
        if (Counter != nullptr)
        {
            const FGpuAccess Cleared[] = {{.Buffer = Counter, .Use = EGpuUse::TransferWrite}};
            FVulkanBarriers::Use(Commands, Frame, Cleared);
            vkCmdFillBuffer(Commands, Counter->Buffer, 0, sizeof(FCullCounts), 0);
        }
        // Occlusion culling reads what the camera saw last frame; without it, as for a new view or scene, everything counts as seen, and the first pass culls as without occlusion
        if (bTwoPasses)
        {
            const uint64 SeenBytes = static_cast<uint64>(FMath::Max(Instances.GetPrimitives().Num(), 1)) * sizeof(uint32);
            const FVulkanBuffer* const Before[2] = {State.Seen[0].Get(), State.Seen[1].Get()};
            Reserve(State.Seen[0], SeenBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Seen last frame");
            Reserve(State.Seen[1], SeenBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Seen this frame");
            const bool bRemade = Before[0] != State.Seen[0].Get() || Before[1] != State.Seen[1].Get();
            if (bRemade || !State.bSeenValid || State.SeenScene != Instances.GetSerial())
            {
                FVulkanBuffer& Last = *State.Seen[State.LastSeen];
                const FGpuAccess Cleared[] = {{.Buffer = &Last, .Use = EGpuUse::TransferWrite}};
                FVulkanBarriers::Use(Commands, Frame, Cleared);
                vkCmdFillBuffer(Commands, Last.Buffer, 0, VK_WHOLE_SIZE, 1);
            }
            Reserve(State.Occlusion[Slot], sizeof(FOcclusion), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Occlusion");
        }
        FGpuAccess Culled[6] = {{.Buffer = Gpu.Primitives.Get(), .Use = EGpuUse::ShaderRead}, {.Buffer = Gpu.Sections.Get(), .Use = EGpuUse::ShaderRead}, {.Buffer = State.DrawCommands[Slot].Get(), .Use = EGpuUse::ShaderWrite}, {.Buffer = State.Visible[Slot].Get(), .Use = EGpuUse::ShaderWrite}};
        int32 CulledCount = 4;
        if (Counter != nullptr)
        {
            Culled[CulledCount++] = {.Buffer = Counter, .Use = EGpuUse::ShaderWrite};
        }
        if (bTwoPasses)
        {
            Culled[CulledCount++] = {.Buffer = State.Seen[State.LastSeen].Get(), .Use = EGpuUse::ShaderRead};
        }
        FVulkanBarriers::Use(Commands, Frame, TArrayView<const FGpuAccess>(Culled, CulledCount));
        Cull = {
            .Primitives = Gpu.Primitives->Address,
            .Sections = Gpu.Sections->Address,
            .Commands = State.DrawCommands[Slot]->Address,
            .Visible = State.Visible[Slot]->Address,
            .Views = State.CullViews[Slot]->Address,
            .Draws = State.BatchDraws[Slot]->Address,
            .Counts = Counter != nullptr ? Counter->Address : 0,
            .Count = static_cast<uint32>(Instances.GetSections().Num()),
            .BatchCount = static_cast<uint32>(Batches.Num()),
            .Eye = {View.Eye.X, View.Eye.Y, View.Eye.Z},
            .Pass = bTwoPasses ? 1u : 0u,
            .Occlusion = bTwoPasses ? State.Occlusion[Slot]->Address : 0,
        };
        if (bTwoPasses)
        {
            // The first pass reads only last frame's answers, which stay where the second pass reads them too
            FOcclusion& Occlusion = *static_cast<FOcclusion*>(State.Occlusion[Slot]->Mapped);
            Occlusion = {};
            Occlusion.SecondView = static_cast<uint32>(SecondView);
            Occlusion.LastSeen = State.Seen[State.LastSeen]->Address;
            Occlusion.Seen = State.Seen[1 - State.LastSeen]->Address;
        }
        BindPipeline(Commands, CullPipeline);
        PushConstants(Commands, &Cull, sizeof(Cull));
        vkCmdDispatch(Commands, (Cull.Count + 63) / 64, static_cast<uint32>(1 + ShadowViewCount), 1);
        Frames.EndZone(Commands);
        if (CascadeCount > 0)
        {
            Frames.BeginZone(Commands, "GPU.Shadows");
            const FShadowPass Pass{.Commands = Commands, .Frames = &Frames, .State = &State, .Slot = Slot, .Gpu = &Gpu, .Batches = Batches, .Eye = View.Eye, .Resolution = Resolution, .Frame = Frame};
            if (SharedCount > 0)
            {
                RecordShadows(Pass, TArrayView<const FShadowCascade>(Cascades.GetData(), SharedCount), 0, 0, 1, *ShadowMap, {{0, 0}, ShadowMap->Extent}, false);
            }
            if (bDrawCached)
            {
                // The kept map holds only the far cascade's tile
                const VkRect2D Area{{CachedArea.Left, CachedArea.Top}, {static_cast<uint32>(CachedArea.Width), static_cast<uint32>(CachedArea.Height)}};
                RecordShadows(Pass, TArrayView<const FShadowCascade>(&Cascades[SharedCount], 1), SharedCount, 0, 1 + SharedCount, *State.CachedMap, Area, false);
                Frames.CountShadowRegions(CachedRegions);
                State.Kept.Cascade = Cascades[SharedCount];
                State.Kept.LodTexels = KeptLodTexels;
            }
            if (bCacheFar)
            {
                RecordKeptCascade(Pass, Cascades[SharedCount], SharedCount, bDrawMoving ? ShadowViewCount : IndexNone);
                Frames.CountMovingCasters(Instances.GetMovingCasterCount());
            }
            Frames.EndZone(Commands);
        }
    }

    // The meshes: with occlusion culling, first what the camera saw last frame, then what the second pass finds the depth of those leaves in sight
    Frames.BeginZone(Commands, "GPU.Meshes");
    const int32 ViewPipeline = GetMeshPipeline(View.ViewMode);
    for (int32 MeshPass = 0; MeshPass < (bTwoPasses ? 2 : 1); ++MeshPass)
    {
        if (MeshPass == 1)
        {
            RecordSecondCull(Commands, Frames, State, Slot, Scene, Set, Size, Gpu, Cull, Frame);
        }
        FGpuAccess MeshAccesses[9] = {{.Image = Set.Light.Get(), .Use = EGpuUse::ColorTarget}, {.Image = Set.Depth.Get(), .Use = EGpuUse::DepthTarget}, {.Buffer = State.Exposure.Get(), .Use = EGpuUse::ShaderRead}};
        int32 MeshAccessCount = 3;
        if (!Batches.IsEmpty())
        {
            MeshAccesses[MeshAccessCount++] = {.Buffer = State.DrawCommands[Slot].Get(), .Use = EGpuUse::IndirectRead};
            MeshAccesses[MeshAccessCount++] = {.Buffer = State.Visible[Slot].Get(), .Use = EGpuUse::ShaderRead};
            MeshAccesses[MeshAccessCount++] = {.Buffer = Gpu.Primitives.Get(), .Use = EGpuUse::ShaderRead};
            MeshAccesses[MeshAccessCount++] = {.Buffer = Gpu.Sections.Get(), .Use = EGpuUse::ShaderRead};
        }
        if (CascadeCount > 0)
        {
            MeshAccesses[MeshAccessCount++] = {.Image = ShadowMap.Get(), .Use = EGpuUse::ShaderRead};
        }
        FVulkanBarriers::Use(Commands, Frame, TArrayView<const FGpuAccess>(MeshAccesses, MeshAccessCount));
        // The second pass draws over the first
        const VkAttachmentLoadOp Load = MeshPass == 0 ? VK_ATTACHMENT_LOAD_OP_CLEAR : VK_ATTACHMENT_LOAD_OP_LOAD;
        const VkRenderingAttachmentInfo ColorAttachment{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = Set.Light->View,
            .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
            .loadOp = Load,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
            .clearValue = {.color = {.float32 = {0.0f, 0.0f, 0.0f, 0.0f}}},
        };
        const VkRenderingAttachmentInfo DepthAttachment{
            .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
            .imageView = Set.Depth->View,
            .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
            .loadOp = Load,
            .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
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
            BindPipeline(Commands, ViewPipeline);
            const FMeshConstants Draw{
                .Scene = ConstantBuffer.Address,
                .Exposure = State.Exposure->Address,
                .Primitives = Gpu.Primitives->Address,
                .Sections = Gpu.Sections->Address,
                .Visible = State.Visible[Slot]->Address,
                .Materials = Device.GetMaterialBuffer().Address,
                .Eye = {View.Eye.X, View.Eye.Y, View.Eye.Z},
                .Frame = static_cast<uint32>(Frame),
                .Pass = MeshPass == 0 ? Cull.Pass : 2u,
                .Unused = 0,
            };
            PushConstants(Commands, &Draw, sizeof(Draw));
        }
        DrawBatches(Commands, Frames, State, Slot, Batches, MeshPass == 0 ? 0 : SecondView * Batches.Num(), ViewPipeline);
        vkCmdEndRendering(Commands);
    }
    Frames.EndZone(Commands);

    // What the camera saw is next frame's to read; a frame culled without occlusion leaves no answers
    if (bTwoPasses)
    {
        State.LastSeen = 1 - State.LastSeen;
        State.SeenScene = Instances.GetSerial();
    }
    State.bSeenValid = bTwoPasses;

    // The counts copied out, for the CPU to read once the frame is done
    if (Counter != nullptr && !Batches.IsEmpty())
    {
        FVulkanBuffer& Counted = *State.VisibleCounts[Slot];
        const FGpuAccess Copied[] = {{.Buffer = Counter, .Use = EGpuUse::TransferRead}, {.Buffer = &Counted, .Use = EGpuUse::TransferWrite}};
        FVulkanBarriers::Use(Commands, Frame, Copied);
        const VkBufferCopy Region{.srcOffset = 0, .dstOffset = 0, .size = sizeof(FCullCounts)};
        vkCmdCopyBuffer(Commands, Counter->Buffer, Counted.Buffer, 1, &Region);
        const FGpuAccess Read[] = {{.Buffer = &Counted, .Use = EGpuUse::HostRead}};
        FVulkanBarriers::Use(Commands, Frame, Read);
        State.bCounted[Slot] = true;
    }

    // The exposure, from what was drawn; views that show their colors as they are keep the last one
    Frames.BeginZone(Commands, "GPU.Exposure");
    const FGpuAccess Measured[] = {{.Image = Set.Light.Get(), .Use = EGpuUse::ShaderRead}, {.Buffer = State.Exposure.Get(), .Use = EGpuUse::ShaderWrite}};
    FVulkanBarriers::Use(Commands, Frame, Measured);
    if (const uint32 Tonemap = GetTonemapMode(View.ViewMode); Tonemap == TonemapLit || Tonemap == TonemapFalseColor)
    {
        const FExposureConstants Exposure{
            .Exposure = State.Exposure->Address,
            .Texture = Set.Light->TextureIndex,
            .DeltaTime = Scene.DeltaTime,
            .ManualEv100 = View.Exposure.ExposureValue,
            .Compensation = View.Exposure.Compensation,
            .Automatic = View.Exposure.bAutomatic ? 1u : 0u,
            .MinimumEv100 = View.Exposure.MinimumExposureValue,
            .MaximumEv100 = View.Exposure.MaximumExposureValue,
            .Speed = View.Exposure.AdaptationSpeed,
        };
        BindPipeline(Commands, ExposurePipeline);
        PushConstants(Commands, &Exposure, sizeof(Exposure));
        vkCmdDispatch(Commands, 1, 1, 1);
    }

    // The light at the probe's pixel, in nits, for the CPU to read once the frame is done
    if (Scene.ProbePixel.IsSet())
    {
        const FGpuAccess Probed[] = {{.Buffer = State.Exposure.Get(), .Use = EGpuUse::ShaderRead}, {.Buffer = State.ProbeResults[Slot].Get(), .Use = EGpuUse::ShaderWrite}};
        FVulkanBarriers::Use(Commands, Frame, Probed);
        const FVector2 Pixel = Scene.ProbePixel.GetValue();
        const FProbeConstants Probe{
            .Exposure = State.Exposure->Address,
            .Result = State.ProbeResults[Slot]->Address,
            .Texture = Set.Light->TextureIndex,
            .X = static_cast<uint32>(FMath::Clamp(static_cast<int32>(Pixel.X), 0, static_cast<int32>(Size.width) - 1)),
            .Y = static_cast<uint32>(FMath::Clamp(static_cast<int32>(Pixel.Y), 0, static_cast<int32>(Size.height) - 1)),
            .Unused = 0,
        };
        BindPipeline(Commands, ProbePipeline);
        PushConstants(Commands, &Probe, sizeof(Probe));
        vkCmdDispatch(Commands, 1, 1, 1);
        const FGpuAccess Read[] = {{.Buffer = State.ProbeResults[Slot].Get(), .Use = EGpuUse::HostRead}};
        FVulkanBarriers::Use(Commands, Frame, Read);
        State.ProbePixels[Slot] = FVector2{static_cast<float>(Probe.X), static_cast<float>(Probe.Y)};
        State.ProbeRequests[Slot] = Scene.ProbeRequest;
    }
    Frames.EndZone(Commands);

    if (HasBloom(Scene))
    {
        Frames.BeginZone(Commands, "GPU.Bloom");
        ReserveBloom(Set);
        RecordBloom(Commands, Frames, Set, Frame);
        Frames.EndZone(Commands);
    }

    // The shapes over the scene, for the target's drawing; with the cascade volumes shown, after them the slices this frame's cascades culled their casters by
    TArray<FDrawShape> Volumes;
    if (View.bCascadeVolumes && bPerspective)
    {
        AddCascadeVolumes(View, Aspect, TArrayView<const FShadowCascade>(Cascades.GetData(), CascadeCount), SharedCount + (bDrawMoving ? 1 : 0), -Sun, Volumes);
    }
    if (Volumes.IsEmpty())
    {
        UploadShapes(Scene.Shapes, State, Slot);
    }
    else
    {
        TArray<FDrawShape> Shapes = Scene.Shapes;
        Shapes.Append(Volumes);
        UploadShapes(Shapes, State, Slot);
    }

    // What the tonemap and the shapes read, ready before the target's drawing starts
    const FGpuAccess Composited[] = {{.Image = Set.Light.Get(), .Use = EGpuUse::ShaderRead}, {.Image = Set.Depth.Get(), .Use = EGpuUse::ShaderRead}, {.Buffer = State.Exposure.Get(), .Use = EGpuUse::ShaderRead}};
    FVulkanBarriers::Use(Commands, Frame, Composited);
    Frames.EndZone(Commands);
}

void MVulkanScene::RecordSecondCull(VkCommandBuffer Commands, MVulkanFrames& Frames, FViewState& State, int32 Slot, const FDrawScene& Scene, FSceneImages& Set, VkExtent2D Size, const FGpuScene& Gpu, const FCullConstants& Cull, uint64 Frame)
{
    Frames.BeginZone(Commands, "GPU.Meshes.Occlusion");

    // Frozen culling keeps the pyramid it froze with, so what it hides stays as it was
    const bool bFrozen = Scene.View.CullViewProjection.IsSet();
    const bool bSameSize = State.PyramidSize.width == Size.width && State.PyramidSize.height == Size.height;
    if (!bFrozen || !State.Pyramid.IsValid() || !bSameSize)
    {
        RecordPyramid(Commands, State, *Set.Depth, Size, Frame);
        State.PyramidViewProjection = Scene.ViewProjection;
        State.PyramidEye = Scene.View.Eye;
    }

    // What the first pass did not read yet: the pyramid and the view it was drawn from
    FOcclusion& Occlusion = *static_cast<FOcclusion*>(State.Occlusion[Slot]->Mapped);
    std::memcpy(Occlusion.ViewProjection, State.PyramidViewProjection.M, sizeof(Occlusion.ViewProjection));
    Occlusion.Eye[0] = State.PyramidEye.X;
    Occlusion.Eye[1] = State.PyramidEye.Y;
    Occlusion.Eye[2] = State.PyramidEye.Z;
    GetPyramidLevels(State.PyramidSize, Occlusion.LevelCount, Occlusion.LevelStarts);
    Occlusion.Size[0] = State.PyramidSize.width;
    Occlusion.Size[1] = State.PyramidSize.height;
    Occlusion.Pyramid = State.Pyramid->Address;
    vmaFlushAllocation(Device.GetAllocator(), State.Occlusion[Slot]->Allocation, 0, VK_WHOLE_SIZE);

    // The camera culled again into its second set of draws
    FGpuAccess Culled[8] = {
        {.Buffer = State.Pyramid.Get(), .Use = EGpuUse::ShaderRead},
        {.Buffer = State.Seen[State.LastSeen].Get(), .Use = EGpuUse::ShaderRead},
        {.Buffer = State.Seen[1 - State.LastSeen].Get(), .Use = EGpuUse::ShaderWrite},
        {.Buffer = Gpu.Primitives.Get(), .Use = EGpuUse::ShaderRead},
        {.Buffer = Gpu.Sections.Get(), .Use = EGpuUse::ShaderRead},
        {.Buffer = State.DrawCommands[Slot].Get(), .Use = EGpuUse::ShaderWrite},
        {.Buffer = State.Visible[Slot].Get(), .Use = EGpuUse::ShaderWrite},
    };
    int32 CulledCount = 7;
    if (State.VisibleCounter.IsValid())
    {
        Culled[CulledCount++] = {.Buffer = State.VisibleCounter.Get(), .Use = EGpuUse::ShaderWrite};
    }
    FVulkanBarriers::Use(Commands, Frame, TArrayView<const FGpuAccess>(Culled, CulledCount));
    FCullConstants Second = Cull;
    Second.Pass = 2;
    BindPipeline(Commands, CullPipeline);
    PushConstants(Commands, &Second, sizeof(Second));
    vkCmdDispatch(Commands, (Second.Count + 63) / 64, 1, 1);
    Frames.EndZone(Commands);
}

void MVulkanScene::RecordPyramid(VkCommandBuffer Commands, FViewState& State, FVulkanImage& Depth, VkExtent2D Size, uint64 Frame)
{
    uint32 LevelCount = 0;
    uint32 Starts[MaxPyramidLevels];
    const uint32 Floats = GetPyramidLevels(Size, LevelCount, Starts);
    Reserve(State.Pyramid, static_cast<uint64>(Floats) * sizeof(float), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Depth pyramid");
    State.PyramidSize = Size;
    BindPipeline(Commands, HzbPipeline);
    for (uint32 Level = 0; Level < LevelCount; ++Level)
    {
        // Each level waits for the one it reads
        const FGpuAccess Read[] = {{.Buffer = State.Pyramid.Get(), .Use = EGpuUse::ShaderWrite}, {.Image = &Depth, .Use = EGpuUse::ShaderRead}};
        FVulkanBarriers::Use(Commands, Frame, TArrayView<const FGpuAccess>(Read, Level == 0 ? 2 : 1));
        const VkExtent2D Target = GetPyramidLevelSize(Size, Level);
        const VkExtent2D Source = Level == 0 ? Size : GetPyramidLevelSize(Size, Level - 1);
        const FHzbConstants Constants{
            .Pyramid = State.Pyramid->Address,
            .SourceSize = {Source.width, Source.height},
            .TargetSize = {Target.width, Target.height},
            .SourceStart = Level == 0 ? 0 : Starts[Level - 1],
            .TargetStart = Starts[Level],
            .DepthTexture = Depth.TextureIndex,
            .FromDepth = Level == 0 ? 1u : 0u,
        };
        PushConstants(Commands, &Constants, sizeof(Constants));
        vkCmdDispatch(Commands, (Target.width + 7) / 8, (Target.height + 7) / 8, 1);
    }
}

VkExtent2D MVulkanScene::GetPyramidLevelSize(VkExtent2D Size, uint32 Level)
{
    // Rounded up, so an odd edge keeps its last pixel
    return {(Size.width + (2u << Level) - 1) >> (Level + 1), (Size.height + (2u << Level) - 1) >> (Level + 1)};
}

uint32 MVulkanScene::GetPyramidLevels(VkExtent2D Size, uint32& OutLevelCount, uint32 (&OutStarts)[MaxPyramidLevels])
{
    uint32 Floats = 0;
    OutLevelCount = 0;
    for (uint32 Level = 0; Level < MaxPyramidLevels; ++Level)
    {
        const VkExtent2D Extent = GetPyramidLevelSize(Size, Level);
        OutStarts[Level] = Floats;
        Floats += Extent.width * Extent.height;
        ++OutLevelCount;
        if (Extent.width <= 1 && Extent.height <= 1)
        {
            break;
        }
    }
    for (uint32 Level = OutLevelCount; Level < MaxPyramidLevels; ++Level)
    {
        OutStarts[Level] = Floats;
    }
    return Floats;
}

void MVulkanScene::RecordShadows(const FShadowPass& Pass, TArrayView<const FShadowCascade> Cascades, int32 FirstZone, int32 FirstTile, int32 FirstView, FVulkanImage& Map, VkRect2D Area, bool bKeep)
{
    const VkCommandBuffer Commands = Pass.Commands;
    MVulkanFrames& Frames = *Pass.Frames;
    FViewState& State = *Pass.State;
    const int32 Resolution = Pass.Resolution;

    // Drawing a part of a map keeps the rest, which must have been drawn before
    const bool bWhole = Area.offset.x == 0 && Area.offset.y == 0 && Area.extent.width == Map.Extent.width && Area.extent.height == Map.Extent.height;
    ENGINE_CHECKF(bWhole || Map.LastUse != EGpuUse::None, "A part of a shadow map is drawn before the whole of it.");

    // Each cascade timed on its own
    static constexpr const char* CascadeZones[MaxCascades] = {"GPU.Shadows.0", "GPU.Shadows.1", "GPU.Shadows.2", "GPU.Shadows.3"};
    const FGpuAccess Drawn[] = {{.Image = &Map, .Use = EGpuUse::DepthTarget}, {.Buffer = State.DrawCommands[Pass.Slot].Get(), .Use = EGpuUse::IndirectRead}, {.Buffer = State.Visible[Pass.Slot].Get(), .Use = EGpuUse::ShaderRead}, {.Buffer = Pass.Gpu->Primitives.Get(), .Use = EGpuUse::ShaderRead}, {.Buffer = Pass.Gpu->Sections.Get(), .Use = EGpuUse::ShaderRead}};
    FVulkanBarriers::Use(Commands, Pass.Frame, Drawn);
    const VkRenderingAttachmentInfo DepthAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Map.View,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .loadOp = bKeep ? VK_ATTACHMENT_LOAD_OP_LOAD : VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.depthStencil = {0.0f, 0}},
    };
    const VkRenderingInfo Rendering{
        .sType = VK_STRUCTURE_TYPE_RENDERING_INFO,
        .renderArea = Area,
        .layerCount = 1,
        .pDepthAttachment = &DepthAttachment,
    };
    vkCmdBeginRendering(Commands, &Rendering);
    const int32 TileSide = static_cast<int32>(ShadowMap->Extent.width) / 2;
    for (int32 Cascade = 0; Cascade < Cascades.Num(); ++Cascade)
    {
        Frames.BeginZone(Commands, CascadeZones[FirstZone + Cascade]);
        const VkOffset2D Origin = GetTileOrigin(FirstTile + Cascade, TileSide);
        const int32 Left = Origin.x;
        const int32 Top = Origin.y;
        const VkViewport Viewport{static_cast<float>(Left), static_cast<float>(Top), static_cast<float>(Resolution), static_cast<float>(Resolution), 0.0f, 1.0f};
        const int32 ScissorLeft = FMath::Max(Left, Area.offset.x);
        const int32 ScissorTop = FMath::Max(Top, Area.offset.y);
        const int32 ScissorRight = FMath::Min(Left + Resolution, Area.offset.x + static_cast<int32>(Area.extent.width));
        const int32 ScissorBottom = FMath::Min(Top + Resolution, Area.offset.y + static_cast<int32>(Area.extent.height));
        const VkRect2D Scissor{{ScissorLeft, ScissorTop}, {static_cast<uint32>(FMath::Max(ScissorRight - ScissorLeft, 0)), static_cast<uint32>(FMath::Max(ScissorBottom - ScissorTop, 0))}};
        vkCmdSetViewport(Commands, 0, 1, &Viewport);
        vkCmdSetScissor(Commands, 0, 1, &Scissor);
        FShadowConstants Constants{.ViewProjection = {}, .Eye = {Pass.Eye.X, Pass.Eye.Y, Pass.Eye.Z}, .Unused = 0, .Primitives = Pass.Gpu->Primitives->Address, .Sections = Pass.Gpu->Sections->Address, .Visible = State.Visible[Pass.Slot]->Address, .Materials = Device.GetMaterialBuffer().Address};
        std::memcpy(Constants.ViewProjection, Cascades[Cascade].ViewProjection.M, sizeof(Constants.ViewProjection));
        PushConstants(Commands, &Constants, sizeof(Constants));

        // The cascade's draws follow the camera's and those of the views before it
        DrawBatches(Commands, Frames, State, Pass.Slot, Pass.Batches, (FirstView + Cascade) * Pass.Batches.Num(), ShadowPipeline);
        Frames.EndZone(Commands);
    }
    Frames.CountCascades(Cascades.Num());
    vkCmdEndRendering(Commands);
}

void MVulkanScene::RecordKeptCascade(const FShadowPass& Pass, const FShadowCascade& Cascade, int32 Tile, int32 MovingView)
{
    const VkCommandBuffer Commands = Pass.Commands;
    FViewState& State = *Pass.State;
    const int32 Resolution = Pass.Resolution;

    // The still casters' map copied whole into the cascade's tile: the shared map is drawn by every view, so the tile cannot keep it
    Pass.Frames->BeginZone(Commands, "GPU.Shadows.Copy");
    const VkOffset2D Origin = GetTileOrigin(Tile, static_cast<int32>(ShadowMap->Extent.width) / 2);
    const FGpuAccess Copied[] = {{.Image = State.CachedMap.Get(), .Use = EGpuUse::TransferRead}, {.Image = ShadowMap.Get(), .Use = EGpuUse::TransferWrite}};
    FVulkanBarriers::Use(Commands, Pass.Frame, Copied);
    const VkImageSubresourceLayers Layers{.aspectMask = VK_IMAGE_ASPECT_DEPTH_BIT, .mipLevel = 0, .baseArrayLayer = 0, .layerCount = 1};
    const VkImageCopy Region{
        .srcSubresource = Layers,
        .srcOffset = {0, 0, 0},
        .dstSubresource = Layers,
        .dstOffset = {Origin.x, Origin.y, 0},
        .extent = {static_cast<uint32>(Resolution), static_cast<uint32>(Resolution), 1},
    };
    vkCmdCopyImage(Commands, State.CachedMap->Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, ShadowMap->Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region);
    Pass.Frames->EndZone(Commands);

    // Then the moving casters drawn over them, tested against their depth
    if (MovingView != IndexNone)
    {
        const VkRect2D Area{Origin, {static_cast<uint32>(Resolution), static_cast<uint32>(Resolution)}};
        RecordShadows(Pass, TArrayView<const FShadowCascade>(&Cascade, 1), Tile, Tile, MovingView, *ShadowMap, Area, true);
    }
}

VkOffset2D MVulkanScene::GetTileOrigin(int32 Tile, int32 TileSide)
{
    return {(Tile % 2) * TileSide, (Tile / 2) * TileSide};
}

void MVulkanScene::AddCascadeVolumes(const FSceneView& View, float Aspect, TArrayView<const FShadowCascade> Cascades, int32 SlicedCount, const FVector& TowardSun, TArray<FDrawShape>& OutShapes)
{
    // A line relative to the eye, over the scene's surfaces
    const auto AddLine = [&OutShapes](const FVector& From, const FVector& To, FColor Color, float Width)
    {
        OutShapes.Add(FDrawShape{.From = {From.X, From.Y, From.Z}, .Size = Width, .To = {To.X, To.Y, To.Z}, .Color = std::bit_cast<uint32>(Color), .Kind = EShapeKind::Line, .Texture = 0, .OnTop = 1, .Unused = 0});
    };
    const TArrayView<const FColor> Ramp = FRenderViews::GetRamp(ESceneViewMode::ShadowCascades);
    for (int32 Index = 0; Index < FMath::Min(SlicedCount, Ramp.Num()); ++Index)
    {
        FVector Corners[8];
        FShadowCascades::GetCasterSlice(View, Aspect, Cascades, Index, Corners);
        const FVector Ray = TowardSun * (2.0f * Cascades[Index].HalfWidth);
        for (int32 Corner = 0; Corner < 8; ++Corner)
        {
            // Each edge once, from the corner whose bit along it is clear, and a ray toward the sun from each corner
            for (int32 Axis = 0; Axis < 3; ++Axis)
            {
                if ((Corner & (1 << Axis)) == 0)
                {
                    AddLine(Corners[Corner], Corners[Corner | (1 << Axis)], Ramp[Index], 2.0f);
                }
            }
            AddLine(Corners[Corner], Corners[Corner] + Ray, Ramp[Index], 1.0f);
        }
    }
}

void MVulkanScene::RecordBloom(VkCommandBuffer Commands, MVulkanFrames& Frames, FSceneImages& Set, uint64 Frame)
{
    // Down: each image a filtered average of the one before, the first of the scene's light
    for (int32 Level = 0; Level < Set.Bloom.Num(); ++Level)
    {
        FVulkanImage& Source = Level == 0 ? *Set.Light : *Set.Bloom[Level - 1];
        FVulkanImage& Target = *Set.Bloom[Level];
        const FGpuAccess Step[] = {{.Image = &Source, .Use = EGpuUse::ShaderRead}, {.Image = &Target, .Use = EGpuUse::ColorTarget}};
        FVulkanBarriers::Use(Commands, Frame, Step);
        const FBloomConstants Constants{
            .SourceTexel = {1.0f / static_cast<float>(Source.Extent.width), 1.0f / static_cast<float>(Source.Extent.height)},
            .Source = Source.TextureIndex,
            .First = Level == 0 ? 1u : 0u,
        };
        DrawOver(Commands, Frames, Target, DownsamplePipeline, &Constants, sizeof(Constants), false);
    }

    // Up: each image adds the blurred one below it
    for (int32 Level = Set.Bloom.Num() - 2; Level >= 0; --Level)
    {
        FVulkanImage& Source = *Set.Bloom[Level + 1];
        FVulkanImage& Target = *Set.Bloom[Level];
        const FGpuAccess Step[] = {{.Image = &Source, .Use = EGpuUse::ShaderRead}, {.Image = &Target, .Use = EGpuUse::ColorTarget}};
        FVulkanBarriers::Use(Commands, Frame, Step);
        const FBloomConstants Constants{
            .SourceTexel = {1.0f / static_cast<float>(Source.Extent.width), 1.0f / static_cast<float>(Source.Extent.height)},
            .Source = Source.TextureIndex,
            .First = 0,
        };
        DrawOver(Commands, Frames, Target, UpsamplePipeline, &Constants, sizeof(Constants), true);
    }
    const FGpuAccess Spread[] = {{.Image = Set.Bloom[0].Get(), .Use = EGpuUse::ShaderRead}};
    FVulkanBarriers::Use(Commands, Frame, Spread);
}

void MVulkanScene::DrawOver(VkCommandBuffer Commands, MVulkanFrames& Frames, FVulkanImage& Target, int32 Pipeline, const void* Constants, uint32 ConstantBytes, bool bLoad)
{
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
    BindPipeline(Commands, Pipeline);
    PushConstants(Commands, Constants, ConstantBytes);
    vkCmdDraw(Commands, 3, 1, 0, 0);
    Frames.CountDraws(1);
    vkCmdEndRendering(Commands);
}

void MVulkanScene::BindPipeline(VkCommandBuffer Commands, int32 Pipeline) const
{
    const VkPipelineBindPoint BindPoint = Pipelines[Pipeline].Compute != nullptr ? VK_PIPELINE_BIND_POINT_COMPUTE : VK_PIPELINE_BIND_POINT_GRAPHICS;
    const VkDescriptorSet TextureSet = Device.GetTextureSet();
    vkCmdBindPipeline(Commands, BindPoint, Pipelines[Pipeline].Handle);
    vkCmdBindDescriptorSets(Commands, BindPoint, Layout, 0, 1, &TextureSet, 0, nullptr);
}

int32 MVulkanScene::GetRunEnd(TArrayView<const MInstanceScene::FBatch> Batches, int32 Start, bool bShadows)
{
    // The batches are sorted by page, then by state, so a page's draws lie side by side, and within it those of each state
    static constexpr int32 MostDrawsPerCall = 65535;
    const uint8 Bits = bShadows ? MInstanceScene::StateMasked : 0xFF;
    const MInstanceScene::FBatch& First = Batches[Start];
    int32 End = Start + 1;
    while (End < Batches.Num() && End - Start < MostDrawsPerCall && Batches[End].Page == First.Page && ((Batches[End].State ^ First.State) & Bits) == 0)
    {
        ++End;
    }
    return End;
}

void MVulkanScene::DrawBatches(VkCommandBuffer Commands, MVulkanFrames& Frames, const FViewState& State, int32 Slot, TArrayView<const MInstanceScene::FBatch> Batches, int32 FirstCommand, int32 Pipeline) const
{
    const VkDeviceSize Offsets[] = {0, 0};
    // Shadows bind their pipeline per run, since a cascade before may have left the cut-out one bound
    const bool bShadows = Pipeline == ShadowPipeline;
    int32 Bound = bShadows ? IndexNone : Pipeline;
    int32 Start = 0;
    while (Start < Batches.Num())
    {
        const MInstanceScene::FBatch& First = Batches[Start];
        const int32 End = GetRunEnd(Batches, Start, bShadows);
        const bool bMasked = (First.State & MInstanceScene::StateMasked) != 0;
        bool bPositions = bShadows;
        if (bShadows && bMasked)
        {
            // A cut-out caster reads its texture coordinate too, and its pipeline sets the faces it culls per run
            if (Bound != MaskedShadowPipeline)
            {
                BindPipeline(Commands, MaskedShadowPipeline);
                Bound = MaskedShadowPipeline;
            }
            vkCmdSetCullMode(Commands, VK_CULL_MODE_NONE);
            vkCmdSetFrontFace(Commands, VK_FRONT_FACE_COUNTER_CLOCKWISE);
            Frames.CountMaskedShadowDraws(1);
            bPositions = false;
        }
        else if (bShadows)
        {
            if (Bound != ShadowPipeline)
            {
                BindPipeline(Commands, ShadowPipeline);
                Bound = ShadowPipeline;
            }
        }
        else
        {
            // Push constants stay across pipelines of the same layout. The debug entry cuts out by
            // itself. A mirrored mesh's triangles wind the other way, so its front faces do too
            const int32 RunPipeline = Pipeline == MeshPipeline && bMasked ? MaskedMeshPipeline : Pipeline;
            if (RunPipeline != Bound)
            {
                BindPipeline(Commands, RunPipeline);
                Bound = RunPipeline;
            }
            vkCmdSetCullMode(Commands, (First.State & MInstanceScene::StateTwoSided) != 0 ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT);
            vkCmdSetFrontFace(Commands, (First.State & MInstanceScene::StateMirrored) != 0 ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE);
        }
        const FMeshPage& Page = Device.GetMeshPage(First.Page);
        const VkBuffer Streams[] = {Page.Positions->Buffer, Page.Attributes->Buffer};
        vkCmdBindVertexBuffers(Commands, 0, bPositions ? 1 : 2, Streams, Offsets);
        vkCmdBindIndexBuffer(Commands, Page.Indices->Buffer, 0, VK_INDEX_TYPE_UINT32);
        // The run's first draw holds how many of its draws culling left work in; the rest are not issued
        const VkDeviceSize Offset = static_cast<VkDeviceSize>(FirstCommand + Start) * sizeof(FDrawCommand);
        const VkBuffer Draws = State.DrawCommands[Slot]->Buffer;
        vkCmdDrawIndexedIndirectCount(Commands, Draws, Offset, Draws, Offset + offsetof(FDrawCommand, DrawCount), static_cast<uint32>(End - Start), sizeof(FDrawCommand));
        Frames.CountDraws(1);
        Start = End;
    }
}

void MVulkanScene::PushConstants(VkCommandBuffer Commands, const void* Constants, uint32 Bytes) const
{
    vkCmdPushConstants(Commands, Layout, PushStages, 0, Bytes, Constants);
}

void MVulkanScene::MakeAmbient(const FSceneView& View, float (&OutSky)[4], float (&OutGround)[4])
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

bool MVulkanScene::HasBloom(const FDrawScene& Scene)
{
    return Scene.View.BloomIntensity > 0.0f && Scene.View.ViewMode == ESceneViewMode::Lit;
}

int32 MVulkanScene::GetMeshPipeline(ESceneViewMode Mode)
{
    switch (Mode)
    {
    case ESceneViewMode::Lit:
    case ESceneViewMode::ExposureFalseColor:
        return MeshPipeline;
    case ESceneViewMode::Wireframe:
        return MeshWirePipeline;
    case ESceneViewMode::Complexity:
        return MeshComplexityPipeline;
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
        return MeshDebugPipeline;
    }
    return MeshPipeline;
}

uint32 MVulkanScene::GetTonemapMode(ESceneViewMode Mode)
{
    switch (Mode)
    {
    case ESceneViewMode::Lit:
    case ESceneViewMode::Lighting:
        return TonemapLit;
    case ESceneViewMode::ExposureFalseColor:
        return TonemapFalseColor;
    case ESceneViewMode::Unlit:
    case ESceneViewMode::Wireframe:
        return TonemapRaw;
    case ESceneViewMode::Complexity:
    case ESceneViewMode::Draws:
    case ESceneViewMode::Instances:
    case ESceneViewMode::MipLevels:
    case ESceneViewMode::ShadowCascades:
    case ESceneViewMode::ShadowRegions:
    case ESceneViewMode::Moved:
    case ESceneViewMode::Lod:
    case ESceneViewMode::Uploaded:
    case ESceneViewMode::Occlusion:
        return TonemapDisplay;
    }
    return TonemapLit;
}

void MVulkanScene::Composite(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, uint64 ViewKey)
{
    const FViewState* const State = Views.Find(ViewKey);
    const VkExtent2D Size{static_cast<uint32>(FMath::Max(Scene.ViewportSize.X, 1.0f)), static_cast<uint32>(FMath::Max(Scene.ViewportSize.Y, 1.0f))};
    const FSceneImages* const Set = Images.Find((static_cast<uint64>(Size.width) << 32) | Size.height);
    if (State == nullptr || Set == nullptr)
    {
        return;
    }

    // An empty scene leaves the target's own background as it is
    if (!IsEmpty(Scene))
    {
        const VkViewport Viewport{Scene.ViewportPosition.X, Scene.ViewportPosition.Y, FMath::Max(Scene.ViewportSize.X, 1.0f), FMath::Max(Scene.ViewportSize.Y, 1.0f), 0.0f, 1.0f};
        const VkRect2D Scissor{{static_cast<int32>(FMath::Max(Scene.ViewportPosition.X, 0.0f)), static_cast<int32>(FMath::Max(Scene.ViewportPosition.Y, 0.0f))}, Size};
        vkCmdSetViewport(Commands, 0, 1, &Viewport);
        vkCmdSetScissor(Commands, 0, 1, &Scissor);
        const bool bBloom = HasBloom(Scene) && !Set->Bloom.IsEmpty();
        const FTonemapConstants Constants{
            .Exposure = State->Exposure->Address,
            .Texture = Set->Light->TextureIndex,
            .Tonemapper = Scene.View.Exposure.Tonemapper == ETonemapper::AgX ? 0u : 1u,
            .Bloom = bBloom ? Set->Bloom[0]->TextureIndex : 0u,
            .BloomLevels = static_cast<uint32>(Set->Bloom.Num()),
            .BloomIntensity = FMath::Clamp(Scene.View.BloomIntensity, 0.0f, 1.0f),
            .ViewMode = GetTonemapMode(Scene.View.ViewMode),
        };
        BindPipeline(Commands, TonemapPipeline);
        PushConstants(Commands, &Constants, sizeof(Constants));
        vkCmdDraw(Commands, 3, 1, 0, 0);
        Frames.CountDraws(1);
    }
    DrawShapes(Commands, Frames, Scene, *State, *Set, 0, State->TestedShapes[State->LastFrame % 2]);
}

void MVulkanScene::DrawForeground(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, uint64 ViewKey)
{
    const FViewState* const State = Views.Find(ViewKey);
    const VkExtent2D Size{static_cast<uint32>(FMath::Max(Scene.ViewportSize.X, 1.0f)), static_cast<uint32>(FMath::Max(Scene.ViewportSize.Y, 1.0f))};
    const FSceneImages* const Set = Images.Find((static_cast<uint64>(Size.width) << 32) | Size.height);
    if (State == nullptr || Set == nullptr)
    {
        return;
    }
    const int32 Slot = static_cast<int32>(State->LastFrame % 2);
    const uint32 Tested = State->TestedShapes[Slot];
    DrawShapes(Commands, Frames, Scene, *State, *Set, Tested, static_cast<uint32>(State->ShapeCount[Slot]) - Tested);
}

void MVulkanScene::DrawShapes(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawScene& Scene, const FViewState& State, const FSceneImages& Set, uint32 First, uint32 Count)
{
    if (Count == 0)
    {
        return;
    }
    const VkExtent2D Size{static_cast<uint32>(FMath::Max(Scene.ViewportSize.X, 1.0f)), static_cast<uint32>(FMath::Max(Scene.ViewportSize.Y, 1.0f))};
    const VkViewport Viewport{Scene.ViewportPosition.X, Scene.ViewportPosition.Y, FMath::Max(Scene.ViewportSize.X, 1.0f), FMath::Max(Scene.ViewportSize.Y, 1.0f), 0.0f, 1.0f};
    const VkRect2D Scissor{{static_cast<int32>(FMath::Max(Scene.ViewportPosition.X, 0.0f)), static_cast<int32>(FMath::Max(Scene.ViewportPosition.Y, 0.0f))}, Size};
    vkCmdSetViewport(Commands, 0, 1, &Viewport);
    vkCmdSetScissor(Commands, 0, 1, &Scissor);

    // Each shape is a quad the shader builds: six corners. The shader reads from the first shape asked for
    const FVector Right = Scene.View.Rotation.RotateVector(FVector::Right());
    const FVector Up = Scene.View.Rotation.RotateVector(FVector::Up());
    FShapeConstants Shapes{
        .ViewProjection = {},
        .Right = {Right.X, Right.Y, Right.Z, 0.0f},
        .Up = {Up.X, Up.Y, Up.Z, 0.0f},
        .Shapes = State.Shapes[State.LastFrame % 2]->Address + static_cast<VkDeviceAddress>(First) * sizeof(FDrawShape),
        .ViewportPosition = {Scene.ViewportPosition.X, Scene.ViewportPosition.Y},
        .ViewportSize = {Viewport.width, Viewport.height},
        .DepthTexture = Set.Depth->TextureIndex,
        .Orthographic = Scene.View.Projection == ECameraProjection::Perspective ? 0u : 1u,
    };
    std::memcpy(Shapes.ViewProjection, Scene.ViewProjection.M, sizeof(Shapes.ViewProjection));
    BindPipeline(Commands, ShapesPipeline);
    PushConstants(Commands, &Shapes, sizeof(Shapes));
    vkCmdDraw(Commands, 6, Count, 0, 0);
    Frames.CountDraws(1);
}

void MVulkanScene::UploadShapes(TArrayView<const FDrawShape> Shapes, FViewState& State, int32 Slot)
{
    State.ShapeCount[Slot] = Shapes.Num();
    State.TestedShapes[Slot] = 0;
    if (Shapes.IsEmpty())
    {
        return;
    }
    const uint64 Bytes = static_cast<uint64>(Shapes.Num()) * sizeof(FDrawShape);
    Reserve(State.Shapes[Slot], Bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Shapes");
    State.TestedShapes[Slot] = WriteShapes(Shapes, static_cast<FDrawShape*>(State.Shapes[Slot]->Mapped));
    vmaFlushAllocation(Device.GetAllocator(), State.Shapes[Slot]->Allocation, 0, VK_WHOLE_SIZE);
}

uint32 MVulkanScene::WriteShapes(TArrayView<const FDrawShape> Shapes, FDrawShape* Out)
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

bool MVulkanScene::IsEmpty(const FDrawScene& Scene)
{
    return Scene.Instances == nullptr || Scene.Instances->GetSectionCount() == 0;
}

MVulkanScene::FGpuScene& MVulkanScene::Upload(VkCommandBuffer Commands, MInstanceScene& Instances, uint64 Frame)
{
    FGpuScene& Gpu = GpuScenes.FindOrAdd(Instances.GetSerial());
    Gpu.LastFrame = Frame;
    if (Gpu.UploadFrame == Frame)
    {
        return Gpu;
    }
    Gpu.UploadFrame = Frame;
    ENGINE_TRACE_SCOPE("Render.Upload");

    // A copy that is new or too small is made twice the size needed, and sent whole
    const TArrayView<const MInstanceScene::FPrimitive> Primitives = Instances.GetPrimitives();
    const TArrayView<const MInstanceScene::FSection> Sections = Instances.GetSections();
    const auto Fit = [this](TUniquePtr<FVulkanBuffer>& Buffer, uint64 Bytes, FStringView Label)
    {
        if (Buffer.IsValid() && Buffer->Size >= Bytes)
        {
            return false;
        }
        Device.ReleaseLater(MoveTemp(Buffer));
        TResult<TUniquePtr<FVulkanBuffer>> Created = Device.CreateBuffer(FMath::Max<uint64>(Bytes * 2, 4096), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT, false, Label);
        ENGINE_CHECKF(Created.IsOk(), "{}", Created.GetError().Message);
        Buffer = Created.StealValue();
        return true;
    };
    const bool bNewPrimitives = Fit(Gpu.Primitives, static_cast<uint64>(Primitives.Num()) * sizeof(MInstanceScene::FPrimitive), "Primitives");
    const bool bNewSections = Fit(Gpu.Sections, static_cast<uint64>(Sections.Num()) * sizeof(MInstanceScene::FSection), "Sections");
    const bool bWhole = bNewPrimitives || bNewSections;

    // The changed records in order, so neighbors go in one copy
    TArray<int32> ChangedPrimitives;
    TArray<int32> ChangedSections;
    if (bWhole)
    {
        ChangedPrimitives.Reserve(Primitives.Num());
        for (int32 Index = 0; Index < Primitives.Num(); ++Index)
        {
            ChangedPrimitives.Add(Index);
        }
        ChangedSections.Reserve(Sections.Num());
        for (int32 Index = 0; Index < Sections.Num(); ++Index)
        {
            ChangedSections.Add(Index);
        }
    }
    else
    {
        for (const int32 Index : Instances.GetChangedPrimitives())
        {
            ChangedPrimitives.Add(Index);
        }
        for (const int32 Index : Instances.GetChangedSections())
        {
            ChangedSections.Add(Index);
        }
        ChangedPrimitives.Sort();
        ChangedSections.Sort();
    }
    Instances.FinishChanges();
    const uint64 PrimitiveBytes = static_cast<uint64>(ChangedPrimitives.Num()) * sizeof(MInstanceScene::FPrimitive);
    const uint64 Bytes = PrimitiveBytes + static_cast<uint64>(ChangedSections.Num()) * sizeof(MInstanceScene::FSection);
    if (Bytes == 0)
    {
        return Gpu;
    }

    // Each record written into this frame's staging buffer, and copied from there to its place
    const int32 Slot = static_cast<int32>(Frame % 2);
    Reserve(Gpu.Staging[Slot], Bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT, true, "Scene changes");
    uint8* const Staged = static_cast<uint8*>(Gpu.Staging[Slot]->Mapped);
    TArray<VkBufferCopy> PrimitiveCopies;
    TArray<VkBufferCopy> SectionCopies;
    const auto Stage = [](TArray<VkBufferCopy>& Copies, uint64 Source, uint64 Target, uint64 Size)
    {
        if (!Copies.IsEmpty() && Copies.Last().srcOffset + Copies.Last().size == Source && Copies.Last().dstOffset + Copies.Last().size == Target)
        {
            Copies.Last().size += Size;
            return;
        }
        Copies.Add({.srcOffset = Source, .dstOffset = Target, .size = Size});
    };
    uint64 Offset = 0;
    for (const int32 Index : ChangedPrimitives)
    {
        MInstanceScene::FPrimitive Primitive = Primitives[Index];
        Primitive.UploadFrame = static_cast<uint32>(Frame);
        std::memcpy(Staged + Offset, &Primitive, sizeof(Primitive));
        Stage(PrimitiveCopies, Offset, static_cast<uint64>(Index) * sizeof(Primitive), sizeof(Primitive));
        Offset += sizeof(Primitive);
    }
    for (const int32 Index : ChangedSections)
    {
        std::memcpy(Staged + Offset, &Sections[Index], sizeof(MInstanceScene::FSection));
        Stage(SectionCopies, Offset, static_cast<uint64>(Index) * sizeof(MInstanceScene::FSection), sizeof(MInstanceScene::FSection));
        Offset += sizeof(MInstanceScene::FSection);
    }
    vmaFlushAllocation(Device.GetAllocator(), Gpu.Staging[Slot]->Allocation, 0, VK_WHOLE_SIZE);
    const FGpuAccess Written[] = {{.Buffer = Gpu.Primitives.Get(), .Use = EGpuUse::TransferWrite}, {.Buffer = Gpu.Sections.Get(), .Use = EGpuUse::TransferWrite}};
    FVulkanBarriers::Use(Commands, Frame, Written);
    if (!PrimitiveCopies.IsEmpty())
    {
        vkCmdCopyBuffer(Commands, Gpu.Staging[Slot]->Buffer, Gpu.Primitives->Buffer, static_cast<uint32>(PrimitiveCopies.Num()), PrimitiveCopies.GetData());
    }
    if (!SectionCopies.IsEmpty())
    {
        vkCmdCopyBuffer(Commands, Gpu.Staging[Slot]->Buffer, Gpu.Sections->Buffer, static_cast<uint32>(SectionCopies.Num()), SectionCopies.GetData());
    }
    return Gpu;
}

TArray<MInstanceScene::FBatch> MVulkanScene::WriteDraws(MInstanceScene& Instances, FViewState& State, int32 Slot, int32 ViewCount, bool bSecondCamera)
{
    ENGINE_TRACE_SCOPE("Render.Draws");
    TArray<MInstanceScene::FBatch> Batches;
    const TArrayView<const int32> Order = Instances.GetBatchOrder();
    const int32 BatchCount = Order.Num();
    if (BatchCount == 0)
    {
        return Batches;
    }

    // Each draw's sections follow those of the draws before it in each view's visible list
    const TArrayView<const MInstanceScene::FBatch> All = Instances.GetBatches();
    const uint64 Count = static_cast<uint64>(Instances.GetSectionCount());
    const uint64 Lists = static_cast<uint64>(ViewCount);
    Reserve(State.Visible[Slot], Lists * Count * sizeof(uint32), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Visible sections");
    Reserve(State.DrawCommands[Slot], Lists * static_cast<uint64>(BatchCount) * sizeof(FDrawCommand), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, true, "Draws");
    Reserve(State.BatchDraws[Slot], static_cast<uint64>(All.Num()) * sizeof(FBatchDraw), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Batch draws");
    // Written here first: the draws' memory is for the GPU, and reading it back is slow
    TArray<FDrawCommand> Draws;
    Draws.SetNum(ViewCount * BatchCount);
    FBatchDraw* const BatchDraws = static_cast<FBatchDraw*>(State.BatchDraws[Slot]->Mapped);
    Batches.Reserve(BatchCount);
    uint32 FirstInstance = 0;
    for (int32 Draw = 0; Draw < BatchCount; ++Draw)
    {
        const MInstanceScene::FBatch& Batch = All[Order[Draw]];
        Draws[Draw] = {.IndexCount = Batch.IndexCount, .InstanceCount = 0, .FirstIndex = Batch.FirstIndex, .VertexOffset = Batch.VertexOffset, .FirstInstance = FirstInstance, .RunStart = 0, .DrawCount = 0, .Unused = 0};
        BatchDraws[Order[Draw]] = {.Draw = static_cast<uint32>(Draw), .LodError = Batch.LodError, .NextLodError = Batch.NextLodError, .Unused = 0};
        FirstInstance += static_cast<uint32>(Batch.Count);
        Batches.Add(Batch);
    }

    // Each draw knows the run it is issued in: the camera's runs split by state, the cascades' by page and cut-out alone
    for (int32 Start = 0; Start < BatchCount;)
    {
        const int32 End = GetRunEnd(Batches, Start, false);
        for (int32 Batch = Start; Batch < End; ++Batch)
        {
            Draws[Batch].RunStart = static_cast<uint32>(Start);
        }
        Start = End;
    }

    // Each other view has the same draws, with a visible list of its own after the camera's; the cascades' runs split by page and cut-out alone
    for (int32 View = 1; View < ViewCount; ++View)
    {
        for (int32 Batch = 0; Batch < BatchCount; ++Batch)
        {
            FDrawCommand& Copy = Draws[View * BatchCount + Batch];
            Copy = Draws[Batch];
            Copy.FirstInstance += static_cast<uint32>(static_cast<uint64>(View) * Count);
        }
        const bool bCamera = bSecondCamera && View == ViewCount - 1;
        for (int32 Start = 0; Start < BatchCount;)
        {
            const int32 End = GetRunEnd(Batches, Start, !bCamera);
            for (int32 Batch = Start; Batch < End; ++Batch)
            {
                Draws[View * BatchCount + Batch].RunStart = static_cast<uint32>(Start);
            }
            Start = End;
        }
    }
    std::memcpy(State.DrawCommands[Slot]->Mapped, Draws.GetData(), static_cast<size_t>(Draws.Num()) * sizeof(FDrawCommand));
    vmaFlushAllocation(Device.GetAllocator(), State.DrawCommands[Slot]->Allocation, 0, VK_WHOLE_SIZE);
    vmaFlushAllocation(Device.GetAllocator(), State.BatchDraws[Slot]->Allocation, 0, VK_WHOLE_SIZE);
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

void MVulkanScene::ReleaseView(FViewState& State)
{
    Device.ReleaseLater(MoveTemp(State.Exposure));
    for (int32 Slot = 0; Slot < 2; ++Slot)
    {
        Device.ReleaseLater(MoveTemp(State.Constants[Slot]));
        Device.ReleaseLater(MoveTemp(State.BatchDraws[Slot]));
        Device.ReleaseLater(MoveTemp(State.DrawCommands[Slot]));
        Device.ReleaseLater(MoveTemp(State.Visible[Slot]));
        Device.ReleaseLater(MoveTemp(State.CullViews[Slot]));
        Device.ReleaseLater(MoveTemp(State.ProbeResults[Slot]));
        Device.ReleaseLater(MoveTemp(State.VisibleCounts[Slot]));
        Device.ReleaseLater(MoveTemp(State.Shapes[Slot]));
        Device.ReleaseLater(MoveTemp(State.Seen[Slot]));
        Device.ReleaseLater(MoveTemp(State.Occlusion[Slot]));
    }
    Device.ReleaseLater(MoveTemp(State.Pyramid));
    Device.ReleaseLater(MoveTemp(State.VisibleCounter));
    Device.ReleaseLater(MoveTemp(State.CachedMap));
}

void MVulkanScene::ReleaseGpuScene(FGpuScene& Gpu)
{
    Device.ReleaseLater(MoveTemp(Gpu.Primitives));
    Device.ReleaseLater(MoveTemp(Gpu.Sections));
    for (TUniquePtr<FVulkanBuffer>& Staging : Gpu.Staging)
    {
        Device.ReleaseLater(MoveTemp(Staging));
    }
}

void MVulkanScene::ReleaseImages(FSceneImages& Set)
{
    Device.ReleaseLater(MoveTemp(Set.Light));
    Device.ReleaseLater(MoveTemp(Set.Depth));
    for (TUniquePtr<FVulkanImage>& Level : Set.Bloom)
    {
        Device.ReleaseLater(MoveTemp(Level));
    }
    Set.Bloom.Clear();
}

void MVulkanScene::ReleaseUnused(uint64 Frame)
{
    for (const uint64 Key : Views.GetKeys())
    {
        FViewState& State = Views.FindChecked(Key);
        if (State.LastFrame + UnusedFrames < Frame)
        {
            ReleaseView(State);
            Views.Remove(Key);
        }
    }

    // The placed meshes of a scene no view drew for a while, as when it was let go of; drawn again, they are sent whole
    for (const uint64 Key : GpuScenes.GetKeys())
    {
        FGpuScene& Gpu = GpuScenes.FindChecked(Key);
        if (Gpu.LastFrame + UnusedFrames < Frame)
        {
            ReleaseGpuScene(Gpu);
            GpuScenes.Remove(Key);
        }
    }

    // A size no view drew in the last frame, as when a pane is being resized, gives its images back at once
    for (const uint64 Key : Images.GetKeys())
    {
        FSceneImages& Set = Images.FindChecked(Key);
        if (Set.LastFrame + 1 < Frame)
        {
            ReleaseImages(Set);
            Images.Remove(Key);
        }
    }
}

void MVulkanScene::ReadFinished(int32 Slot)
{
#if !ENGINE_BUILD_SHIPPING
    // The instances every camera saw in the finished frame, after culling, and the triangles of every view
    bool bCounted = false;
    uint64 VisibleInstances = 0;
    uint64 Triangles = 0;
    uint64 ShadowTriangles = 0;
    uint64 ShadowDraws = 0;
    uint64 Occluded = 0;
    for (auto& [Key, State] : Views)
    {
        if (!State.bCounted[Slot] || !State.VisibleCounts[Slot].IsValid())
        {
            continue;
        }
        const FVulkanBuffer& Buffer = *State.VisibleCounts[Slot];
        vmaInvalidateAllocation(Device.GetAllocator(), Buffer.Allocation, 0, VK_WHOLE_SIZE);
        FCullCounts Counts;
        std::memcpy(&Counts, Buffer.Mapped, sizeof(Counts));
        VisibleInstances += Counts.VisibleInstances;
        Triangles += Counts.Triangles;
        ShadowTriangles += Counts.ShadowTriangles;
        ShadowDraws += Counts.ShadowDraws;
        Occluded += Counts.Occluded;
        State.bCounted[Slot] = false;
        bCounted = true;
    }
    if (bCounted)
    {
        ENGINE_TRACE_COUNTER("Render.VisibleInstances", VisibleInstances);
        ENGINE_TRACE_COUNTER("Render.Triangles", Triangles);
        ENGINE_TRACE_COUNTER("Render.ShadowTriangles", ShadowTriangles);
        ENGINE_TRACE_COUNTER("Render.ShadowDraws", ShadowDraws);
        ENGINE_TRACE_COUNTER("Render.Occluded", Occluded);
    }
#endif

    for (auto& [Key, State] : Views)
    {
        if (!State.ProbePixels[Slot].IsSet() || !State.ProbeResults[Slot].IsValid())
        {
            continue;
        }
        const FVulkanBuffer& Buffer = *State.ProbeResults[Slot];
        vmaInvalidateAllocation(Device.GetAllocator(), Buffer.Allocation, 0, VK_WHOLE_SIZE);
        FProbeResult Result;
        std::memcpy(&Result, Buffer.Mapped, sizeof(Result));

        // A light meter's exposure value for a luminance L in nits is log2(L * 100 / 12.5)
        FLightProbe Probe;
        Probe.Pixel = State.ProbePixels[Slot].GetValue();
        Probe.Light = {Result.Light[0], Result.Light[1], Result.Light[2], Result.Light[3]};
        Probe.Luminance = 0.2126f * Result.Light[0] + 0.7152f * Result.Light[1] + 0.0722f * Result.Light[2];
        Probe.Ev100 = std::log2(FMath::Max(Probe.Luminance, 1.0e-10f) * 8.0f);
        Probe.Stops = std::log2(FMath::Max(Probe.Luminance * Result.Exposure, 1.0e-10f) / 0.18f);
        Probe.ViewEv100 = std::log2(1.0f / (1.2f * FMath::Max(Result.Exposure, 1.0e-30f)));
        Probe.Request = State.ProbeRequests[Slot];
        State.Probe = Probe;
        State.ProbePixels[Slot].Reset();
    }
}

TOptional<FLightProbe> MVulkanScene::GetLightProbe(uint64 TargetSerial) const
{
    // The latest of the views drawn into the target that has a reading
    const FViewState* Latest = nullptr;
    for (const auto& [Key, State] : Views)
    {
        if (State.TargetSerial == TargetSerial && State.Probe.IsSet() && (Latest == nullptr || State.LastFrame > Latest->LastFrame))
        {
            Latest = &State;
        }
    }
    if (Latest == nullptr)
    {
        return {};
    }
    return Latest->Probe;
}

TResult<void> MVulkanScene::ReloadShader(FStringView Name, TArrayView<const uint32> Spirv)
{
    // Every pipeline of the file is made again, and all of them change, or none
    TArray<int32> Matching;
    TArray<VkPipeline> Created;
    TResult<void> Result;
    for (int32 Index = 0; Index < PipelineCount && Result.IsOk(); ++Index)
    {
        if (FStringView(Pipelines[Index].Shader) != Name)
        {
            continue;
        }
        TResult<VkPipeline> Pipeline = CreatePipeline(Pipelines[Index], Spirv);
        if (Pipeline.IsError())
        {
            Result = Pipeline.GetError();
            continue;
        }
        Matching.Add(Index);
        Created.Add(Pipeline.GetValue());
    }
    const VkDevice Handle = Device.GetDevice();
    if (Result.IsError())
    {
        for (const VkPipeline Pipeline : Created)
        {
            vkDestroyPipeline(Handle, Pipeline, nullptr);
        }
        return Result;
    }
    if (Matching.IsEmpty())
    {
        return MakeError("No pipeline uses the shader {}.", Name);
    }
    vkDeviceWaitIdle(Handle);
    for (int32 Index = 0; Index < Matching.Num(); ++Index)
    {
        vkDestroyPipeline(Handle, Pipelines[Matching[Index]].Handle, nullptr);
        Pipelines[Matching[Index]].Handle = Created[Index];
    }

    // A new shadow or culling shader may draw other casters, so every cached map is drawn again whole
    if (Name == "Shadow" || Name == "Cull")
    {
        for (auto& [Key, State] : Views)
        {
            State.Kept = {};
        }
    }
    return {};
}

TResult<void> MVulkanScene::CreatePipelines()
{
    const VkDescriptorSetLayout TextureLayout = Device.GetTextureLayout();
    const VkPushConstantRange PushConstants{.stageFlags = PushStages, .offset = 0, .size = PushConstantBytes};
    const VkPipelineLayoutCreateInfo LayoutInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_LAYOUT_CREATE_INFO, .setLayoutCount = 1, .pSetLayouts = &TextureLayout, .pushConstantRangeCount = 1, .pPushConstantRanges = &PushConstants};
    if (vkCreatePipelineLayout(Device.GetDevice(), &LayoutInfo, nullptr, &Layout) != VK_SUCCESS)
    {
        return MakeError("Cannot create the 3D pipelines' layout.");
    }
    static_assert(sizeof(FShadowConstants) <= PushConstantBytes && sizeof(FCullConstants) <= PushConstantBytes && sizeof(FExposureConstants) <= PushConstantBytes && sizeof(FHzbConstants) <= PushConstantBytes, "Push constants fit the layout");

    Pipelines[MeshPipeline] = {.Shader = "Mesh", .Vertex = "VertexMain", .Fragment = "FragmentMain", .Input = EVertexInput::Mesh, .Color = LightFormat, .Depth = DepthFormat, .Label = "Meshes"};
    Pipelines[MaskedMeshPipeline] = {.Shader = "Mesh", .Vertex = "VertexMain", .Fragment = "MaskedMain", .Input = EVertexInput::Mesh, .Color = LightFormat, .Depth = DepthFormat, .Label = "Masked meshes"};
    Pipelines[ShadowPipeline] = {.Shader = "Shadow", .Vertex = "VertexMain", .Input = EVertexInput::Position, .Depth = DepthFormat, .Label = "Shadows"};
    Pipelines[MaskedShadowPipeline] = {.Shader = "Shadow", .Vertex = "MaskedVertexMain", .Fragment = "MaskedFragmentMain", .Input = EVertexInput::Mesh, .Depth = DepthFormat, .Label = "Cut-out shadows"};
    Pipelines[TonemapPipeline] = {.Shader = "Tonemap", .Vertex = "VertexMain", .Fragment = "FragmentMain", .Color = MVulkanFrames::ColorFormat, .Blend = EBlend::Over, .Label = "Tonemap"};
    Pipelines[DownsamplePipeline] = {.Shader = "Bloom", .Vertex = "VertexMain", .Fragment = "DownsampleMain", .Color = LightFormat, .Label = "Bloom down"};
    Pipelines[UpsamplePipeline] = {.Shader = "Bloom", .Vertex = "VertexMain", .Fragment = "UpsampleMain", .Color = LightFormat, .Blend = EBlend::Add, .Label = "Bloom up"};
    Pipelines[CullPipeline] = {.Shader = "Cull", .Compute = "CullMain", .Label = "Culling"};
    Pipelines[HzbPipeline] = {.Shader = "Hzb", .Compute = "HzbMain", .Label = "Depth pyramid"};
    Pipelines[ExposurePipeline] = {.Shader = "Exposure", .Compute = "MeasureMain", .Label = "Exposure"};
    Pipelines[ProbePipeline] = {.Shader = "Probe", .Compute = "ProbeMain", .Label = "Probe"};
    Pipelines[MeshDebugPipeline] = {.Shader = "Mesh", .Vertex = "VertexMain", .Fragment = "FragmentDebug", .Input = EVertexInput::Mesh, .Color = LightFormat, .Depth = DepthFormat, .Label = "Meshes in a view mode"};
    Pipelines[MeshWirePipeline] = {.Shader = "Mesh", .Vertex = "VertexMain", .Fragment = "FragmentDebug", .Input = EVertexInput::Mesh, .Color = LightFormat, .Depth = DepthFormat, .bWire = true, .Label = "Meshes' edges"};
    Pipelines[MeshComplexityPipeline] = {.Shader = "Mesh", .Vertex = "VertexMain", .Fragment = "FragmentDebug", .Input = EVertexInput::Mesh, .Color = LightFormat, .Depth = DepthFormat, .Blend = EBlend::Add, .bDepthTest = false, .Label = "Meshes' layers"};
    Pipelines[ShapesPipeline] = {.Shader = "Shapes", .Vertex = "VertexMain", .Fragment = "FragmentMain", .Color = MVulkanFrames::ColorFormat, .Blend = EBlend::Over, .Label = "Shapes"};

    // Each shader file built into the program makes its pipelines as a reload would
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
        {"Hzb", HzbSpirv},
        {"Exposure", ExposureSpirv},
        {"Probe", ProbeSpirv},
        {"Shapes", ShapesSpirv},
    };
    for (const FShader& Shader : Shaders)
    {
        if (const TResult<void> Result = ReloadShader(Shader.Name, Shader.Spirv); Result.IsError())
        {
            return Result;
        }
    }
    return {};
}

TResult<VkPipeline> MVulkanScene::CreatePipeline(const FPipeline& Pipeline, TArrayView<const uint32> Spirv)
{
    const VkDevice Handle = Device.GetDevice();
    const VkShaderModuleCreateInfo ModuleInfo{.sType = VK_STRUCTURE_TYPE_SHADER_MODULE_CREATE_INFO, .codeSize = static_cast<size_t>(Spirv.Num()) * sizeof(uint32), .pCode = Spirv.GetData()};
    VkShaderModule Module = VK_NULL_HANDLE;
    if (vkCreateShaderModule(Handle, &ModuleInfo, nullptr, &Module) != VK_SUCCESS)
    {
        return MakeError("Cannot load the shader of the pipeline '{}'.", Pipeline.Label);
    }
    VkPipeline Created = VK_NULL_HANDLE;
    VkResult Result = VK_SUCCESS;
    if (Pipeline.Compute != nullptr)
    {
        const VkComputePipelineCreateInfo PipelineInfo{
            .sType = VK_STRUCTURE_TYPE_COMPUTE_PIPELINE_CREATE_INFO,
            .stage = {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_COMPUTE_BIT, .module = Module, .pName = Pipeline.Compute},
            .layout = Layout,
        };
        Result = vkCreateComputePipelines(Handle, VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Created);
    }
    else
    {
        const VkPipelineShaderStageCreateInfo Stages[] = {
            {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_VERTEX_BIT, .module = Module, .pName = Pipeline.Vertex},
            {.sType = VK_STRUCTURE_TYPE_PIPELINE_SHADER_STAGE_CREATE_INFO, .stage = VK_SHADER_STAGE_FRAGMENT_BIT, .module = Module, .pName = Pipeline.Fragment},
        };

        // A mesh's vertex: the position from the stream of positions, then normal, texture point and
        // tangent from the stream beside it; depth reads the positions alone
        const VkVertexInputBindingDescription Bindings[] = {
            {.binding = 0, .stride = static_cast<uint32>(sizeof(FVector)), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX},
            {.binding = 1, .stride = static_cast<uint32>(sizeof(FMeshAttributes)), .inputRate = VK_VERTEX_INPUT_RATE_VERTEX},
        };
        const VkVertexInputAttributeDescription Attributes[] = {
            {.location = 0, .binding = 0, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = 0},
            {.location = 1, .binding = 1, .format = VK_FORMAT_R32G32B32_SFLOAT, .offset = offsetof(FMeshAttributes, Normal)},
            {.location = 2, .binding = 1, .format = VK_FORMAT_R32G32_SFLOAT, .offset = offsetof(FMeshAttributes, TextureCoordinate)},
            {.location = 3, .binding = 1, .format = VK_FORMAT_R32G32B32A32_SFLOAT, .offset = offsetof(FMeshAttributes, Tangent)},
        };
        static_assert(offsetof(FMeshAttributes, TangentSign) == offsetof(FMeshAttributes, Tangent) + sizeof(FVector), "The tangent and its sign are read as one float4");
        uint32 BindingCount = 0;
        uint32 AttributeCount = 0;
        if (Pipeline.Input == EVertexInput::Mesh)
        {
            BindingCount = 2;
            AttributeCount = 4;
        }
        else if (Pipeline.Input == EVertexInput::Position)
        {
            BindingCount = 1;
            AttributeCount = 1;
        }
        const VkPipelineVertexInputStateCreateInfo VertexInput{
            .sType = VK_STRUCTURE_TYPE_PIPELINE_VERTEX_INPUT_STATE_CREATE_INFO,
            .vertexBindingDescriptionCount = BindingCount,
            .pVertexBindingDescriptions = Bindings,
            .vertexAttributeDescriptionCount = AttributeCount,
            .pVertexAttributeDescriptions = Attributes,
        };
        const VkPipelineInputAssemblyStateCreateInfo Assembly{.sType = VK_STRUCTURE_TYPE_PIPELINE_INPUT_ASSEMBLY_STATE_CREATE_INFO, .topology = VK_PRIMITIVE_TOPOLOGY_TRIANGLE_LIST};
        const VkPipelineViewportStateCreateInfo ViewportState{.sType = VK_STRUCTURE_TYPE_PIPELINE_VIEWPORT_STATE_CREATE_INFO, .viewportCount = 1, .scissorCount = 1};

        // Both sides drawn: the mesh shader turns the normal of a back face around. Turning glTF into the
        // engine's axes mirrors it, and the view mirrors it again, so a glTF front face stays counterclockwise
        const VkPipelineRasterizationStateCreateInfo Rasterization{.sType = VK_STRUCTURE_TYPE_PIPELINE_RASTERIZATION_STATE_CREATE_INFO, .polygonMode = Pipeline.bWire ? VK_POLYGON_MODE_LINE : VK_POLYGON_MODE_FILL, .cullMode = VK_CULL_MODE_NONE, .frontFace = VK_FRONT_FACE_COUNTER_CLOCKWISE, .lineWidth = 1.0f};
        const VkPipelineMultisampleStateCreateInfo Multisample{.sType = VK_STRUCTURE_TYPE_PIPELINE_MULTISAMPLE_STATE_CREATE_INFO, .rasterizationSamples = VK_SAMPLE_COUNT_1_BIT};

        // Nearer is larger: depth is reversed
        const bool bDepth = Pipeline.Depth != VK_FORMAT_UNDEFINED && Pipeline.bDepthTest;
        const VkPipelineDepthStencilStateCreateInfo DepthState{.sType = VK_STRUCTURE_TYPE_PIPELINE_DEPTH_STENCIL_STATE_CREATE_INFO, .depthTestEnable = bDepth, .depthWriteEnable = bDepth, .depthCompareOp = VK_COMPARE_OP_GREATER_OR_EQUAL};
        VkPipelineColorBlendAttachmentState Blending{.blendEnable = Pipeline.Blend != EBlend::None, .colorWriteMask = VK_COLOR_COMPONENT_R_BIT | VK_COLOR_COMPONENT_G_BIT | VK_COLOR_COMPONENT_B_BIT | VK_COLOR_COMPONENT_A_BIT};
        if (Pipeline.Blend != EBlend::None)
        {
            Blending.srcColorBlendFactor = VK_BLEND_FACTOR_ONE;
            Blending.dstColorBlendFactor = Pipeline.Blend == EBlend::Over ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
            Blending.colorBlendOp = VK_BLEND_OP_ADD;
            Blending.srcAlphaBlendFactor = VK_BLEND_FACTOR_ONE;
            Blending.dstAlphaBlendFactor = Pipeline.Blend == EBlend::Over ? VK_BLEND_FACTOR_ONE_MINUS_SRC_ALPHA : VK_BLEND_FACTOR_ONE;
            Blending.alphaBlendOp = VK_BLEND_OP_ADD;
        }
        const bool bColor = Pipeline.Color != VK_FORMAT_UNDEFINED;
        const VkPipelineColorBlendStateCreateInfo BlendState{.sType = VK_STRUCTURE_TYPE_PIPELINE_COLOR_BLEND_STATE_CREATE_INFO, .attachmentCount = bColor ? 1u : 0u, .pAttachments = &Blending};
        // Lit meshes set which faces they cull, and which way front faces wind, per run of draws
        const VkDynamicState DynamicStates[] = {VK_DYNAMIC_STATE_VIEWPORT, VK_DYNAMIC_STATE_SCISSOR, VK_DYNAMIC_STATE_CULL_MODE, VK_DYNAMIC_STATE_FRONT_FACE};
        const VkPipelineDynamicStateCreateInfo Dynamic{.sType = VK_STRUCTURE_TYPE_PIPELINE_DYNAMIC_STATE_CREATE_INFO, .dynamicStateCount = Pipeline.Input == EVertexInput::Mesh ? 4u : 2u, .pDynamicStates = DynamicStates};
        const VkPipelineRenderingCreateInfo RenderingInfo{.sType = VK_STRUCTURE_TYPE_PIPELINE_RENDERING_CREATE_INFO, .colorAttachmentCount = bColor ? 1u : 0u, .pColorAttachmentFormats = &Pipeline.Color, .depthAttachmentFormat = Pipeline.Depth};
        const VkGraphicsPipelineCreateInfo PipelineInfo{
            .sType = VK_STRUCTURE_TYPE_GRAPHICS_PIPELINE_CREATE_INFO,
            .pNext = &RenderingInfo,
            .stageCount = Pipeline.Fragment != nullptr ? 2u : 1u,
            .pStages = Stages,
            .pVertexInputState = &VertexInput,
            .pInputAssemblyState = &Assembly,
            .pViewportState = &ViewportState,
            .pRasterizationState = &Rasterization,
            .pMultisampleState = &Multisample,
            .pDepthStencilState = &DepthState,
            .pColorBlendState = &BlendState,
            .pDynamicState = &Dynamic,
            .layout = Layout,
        };
        Result = vkCreateGraphicsPipelines(Handle, VK_NULL_HANDLE, 1, &PipelineInfo, nullptr, &Created);
    }
    vkDestroyShaderModule(Handle, Module, nullptr);
    if (Result != VK_SUCCESS)
    {
        return MakeError("Cannot create the pipeline '{}': Vulkan error {}.", Pipeline.Label, static_cast<int32>(Result));
    }
    Device.SetName(VK_OBJECT_TYPE_PIPELINE, reinterpret_cast<uint64>(Created), Pipeline.Label);
    return Created;
}

MVulkanScene::FViewState& MVulkanScene::FindView(uint64 Key, uint64 TargetSerial)
{
    FViewState& State = Views.FindOrAdd(Key);
    State.TargetSerial = TargetSerial;
    if (State.Exposure.IsValid())
    {
        return State;
    }

    // The first exposure, until the first measure: a sunny day's
    TResult<TUniquePtr<FVulkanBuffer>> Exposure = Device.CreateBuffer(sizeof(FExposureState), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Exposure");
    ENGINE_CHECKF(Exposure.IsOk(), "{}", Exposure.GetError().Message);
    State.Exposure = Exposure.StealValue();
    const FExposureState Initial{.Ev100 = 15.0f, .Exposure = 1.0f / (1.2f * 32768.0f), .Scale = 1.0f, .Measured = 0.0f};
    const TResult<void> Uploaded = Device.Upload(*State.Exposure, TArrayView<const uint8>(reinterpret_cast<const uint8*>(&Initial), sizeof(Initial)));
    ENGINE_CHECKF(Uploaded.IsOk(), "{}", Uploaded.GetError().Message);
    for (int32 Slot = 0; Slot < 2; ++Slot)
    {
        TResult<TUniquePtr<FVulkanBuffer>> Constants = Device.CreateBuffer(sizeof(FSceneConstants), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Scene constants");
        TResult<TUniquePtr<FVulkanBuffer>> CullViews = Device.CreateBuffer(sizeof(FCullView) * MaxViews, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Culling views");
        TResult<TUniquePtr<FVulkanBuffer>> Probe = Device.CreateReadBackBuffer(sizeof(FProbeResult), "Light probe");
        ENGINE_CHECKF(Constants.IsOk() && CullViews.IsOk() && Probe.IsOk(), "Cannot create the buffers of a 3D view.");
        State.Constants[Slot] = Constants.StealValue();
        State.CullViews[Slot] = CullViews.StealValue();
        State.ProbeResults[Slot] = Probe.StealValue();
    }
#if !ENGINE_BUILD_SHIPPING
    // The count of what the camera sees, for Insights; Shipping counts nothing
    TResult<TUniquePtr<FVulkanBuffer>> Counter = Device.CreateBuffer(sizeof(FCullCounts), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_TRANSFER_SRC_BIT, false, "Culling counter");
    ENGINE_CHECKF(Counter.IsOk(), "{}", Counter.GetError().Message);
    State.VisibleCounter = Counter.StealValue();
    for (int32 Slot = 0; Slot < 2; ++Slot)
    {
        TResult<TUniquePtr<FVulkanBuffer>> Counted = Device.CreateReadBackBuffer(sizeof(FCullCounts), "Culling counts");
        ENGINE_CHECKF(Counted.IsOk(), "{}", Counted.GetError().Message);
        State.VisibleCounts[Slot] = Counted.StealValue();
    }
#endif
    return State;
}

MVulkanScene::FSceneImages& MVulkanScene::FindImages(VkExtent2D Size, uint64 Frame)
{
    FSceneImages& Set = Images.FindOrAdd((static_cast<uint64>(Size.width) << 32) | Size.height);
    Set.LastFrame = Frame;
    if (Set.Light.IsValid())
    {
        return Set;
    }

    // Depth is also read by later drawing, so it is kept and sampled
    TResult<TUniquePtr<FVulkanImage>> Light = Device.CreateImage(Size.width, Size.height, LightFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Scene light");
    TResult<TUniquePtr<FVulkanImage>> Depth = Device.CreateImage(Size.width, Size.height, DepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Scene depth");
    ENGINE_CHECKF(Light.IsOk() && Depth.IsOk(), "Cannot create the images of a 3D scene.");
    Set.Light = Light.StealValue();
    Set.Depth = Depth.StealValue();
    Device.AddTexture(*Set.Light);
    Device.AddTexture(*Set.Depth);
    return Set;
}

void MVulkanScene::ReserveShadowMap(int32 Resolution)
{
    // The map only grows, so views asking for different resolutions in one frame share it
    const uint32 Side = static_cast<uint32>(Resolution) * 2;
    if (ShadowMap.IsValid() && ShadowMap->Extent.width >= Side)
    {
        return;
    }
    Device.ReleaseLater(MoveTemp(ShadowMap));
    TResult<TUniquePtr<FVulkanImage>> Map = Device.CreateImage(Side, Side, DepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT | VK_IMAGE_USAGE_TRANSFER_DST_BIT, "Shadow map");
    ENGINE_CHECKF(Map.IsOk(), "{}", Map.GetError().Message);
    ShadowMap = Map.StealValue();
    Device.AddTexture(*ShadowMap);
}

void MVulkanScene::ReserveBloom(FSceneImages& Set)
{
    if (!Set.Bloom.IsEmpty())
    {
        return;
    }

    // Halving until the smaller side would fall below the smallest the chain keeps
    const VkExtent2D Size = Set.Light->Extent;
    for (int32 Level = 0; Level < MaxBloomLevels && (FMath::Min(Size.width, Size.height) >> (Level + 1)) >= SmallestBloomSide; ++Level)
    {
        TResult<TUniquePtr<FVulkanImage>> Image = Device.CreateImage(FMath::Max(Size.width >> (Level + 1), 1u), FMath::Max(Size.height >> (Level + 1), 1u), LightFormat, VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Bloom");
        ENGINE_CHECKF(Image.IsOk(), "{}", Image.GetError().Message);
        Set.Bloom.Add(Image.StealValue());
        Device.AddTexture(*Set.Bloom.Last());
    }
}

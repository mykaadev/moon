#include "Rendering/Vulkan/MVulkanScene.h"

#include "Rendering/Data/FDrawList.h"
#include "Meshes/Data/FMeshData.h"
#include "Rendering/Library/FLightCulling.h"
#include "Rendering/Library/FRenderViews.h"
#include "Rendering/Library/FShaderLayout.h"
#include "Rendering/Library/FShadowCascades.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"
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
#include "Shaders/Shapes.layout.h"
#include "Shaders/Shapes.spv.h"
#include "Shaders/Tonemap.layout.h"
#include "Shaders/Tonemap.spv.h"

#include <bit>
#include <cmath>
#include <cstddef>
#include <cstring>

static constexpr FLogCategory LogVulkanScene{"Vulkan"};

// Frames a view may go undrawn, or its kept shadow map unused, before they are released
static constexpr uint64 UnusedFrames = 120;

// A cached shadow map whose key changed twice within this many seconds is drawn fresh each frame instead
static constexpr float SteadyKeySeconds = 1.0f;

// The most cascades the sun's shadows have, and the views culling sees: the camera's, then each cascade's
static constexpr int32 MaxCascades = 4;
static constexpr int32 MaxViews = 1 + MaxCascades;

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

    /** 1 for the kept cascade, which is drawn only where its casters changed */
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

// One placed mesh run as the shaders read it
struct FInstanceData final
{
    /** Mesh to world space, by column, relative to the eye */
    float World[16];

    /** Multiplies the material's base color */
    float Tint[3];

    /** Multiplies the light the material gives off */
    float EmissiveScale;

    /** The sphere around it: center and radius */
    float Sphere[4];

    /** Its material's slot in the material buffer */
    uint32 Material;

    /** Which cell of the material's numbered images it shows */
    uint32 Cell;

    /** What it does besides drawing: InstanceCastsShadows, InstanceMirrored, InstanceMoved */
    uint32 Flags;

    /** Its draw */
    uint32 Batch;

    /** The number its caller gave it, which lasts from frame to frame */
    uint32 Id;

    /** Its level of detail in the low 8 bits, how many levels its mesh has in the next 8 */
    uint32 Lod;
    uint32 Unused[2];
};
static_assert(sizeof(FInstanceData) == 128, "The shaders read 128 bytes per instance");

// The bits of an instance's flags: it casts the sun's shadows, its transform mirrors it (which turns its bitangents around), it moved this step
static constexpr uint32 InstanceCastsShadows = 1;
static constexpr uint32 InstanceMirrored = 2;
static constexpr uint32 InstanceMoved = 4;

// What the mesh shader gets
struct FMeshConstants final
{
    /** Where the scene's constants, the exposure, the instances and the visible lists are */
    VkDeviceAddress Scene;
    VkDeviceAddress Exposure;
    VkDeviceAddress Instances;
    VkDeviceAddress Visible;

    /** Where every mesh's materials are */
    VkDeviceAddress Materials;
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
    float Planes[12][4];

    /** 1 when only shadow casters count */
    uint32 ShadowsOnly;

    /** Casters with a smaller bounding radius are skipped, in centimeters */
    float MinRadius;

    /** How much of the view's height a sphere of radius 1 spans, which picks the level of detail; with perspective, at a distance of 1 */
    float LodScale;

    /** 1 when a sphere's size on screen shrinks with its distance from the eye */
    uint32 LodPerspective;

    /** How many of Planes it tests */
    uint32 PlaneCount;
    uint32 Unused[3];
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

    /** Where culling counts what it lets through, as FCullCounts; zero for no count */
    VkDeviceAddress Counts;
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
static_assert(FShaderLayout::Matches<FInstanceData>(MeshLayout, "FInstance"), "FInstanceData differs from the mesh shader's FInstance");
static_assert(FShaderLayout::Matches<FDrawLight>(MeshLayout, "FLight"), "FDrawLight differs from the mesh shader's FLight");
static_assert(FShaderLayout::Matches<FExposureState>(MeshLayout, "FExposure"), "FExposureState differs from the mesh shader's FExposure");
static_assert(FShaderLayout::Matches<FMeshConstants>(MeshLayout, "FMeshConstants"), "FMeshConstants differs from the mesh shader's");
static_assert(FShaderLayout::Matches<FGpuMaterial>(MeshLayout, "FMaterial"), "FGpuMaterial differs from the mesh shader's FMaterial");
static_assert(FShaderLayout::Matches<FInstanceData>(CullLayout, "FInstance"), "FInstanceData differs from the culling shader's FInstance");
static_assert(FShaderLayout::Matches<FCullView>(CullLayout, "FCullView"), "FCullView differs from the culling shader's");
static_assert(FShaderLayout::Matches<FDrawCommand>(CullLayout, "FDrawCommand"), "FDrawCommand differs from the culling shader's");
static_assert(FShaderLayout::Matches<FCullCounts>(CullLayout, "FCullCounts"), "FCullCounts differs from the culling shader's");
static_assert(FShaderLayout::Matches<FCullConstants>(CullLayout, "FCullConstants"), "FCullConstants differs from the culling shader's");
static_assert(FShaderLayout::Matches<FInstanceData>(ShadowLayout, "FInstance"), "FInstanceData differs from the shadow shader's FInstance");
static_assert(FShaderLayout::Matches<FShadowConstants>(ShadowLayout, "FShadowConstants"), "FShadowConstants differs from the shadow shader's");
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

    // The sun's cascades, each a tile of the shared map: two across, then two down. Only drawn when something casts
    const bool bCasters = Scene.Meshes.ContainsByPredicate([](const FDrawMesh& Mesh)
    {
        return Mesh.bCastShadows;
    });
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

    // The cached cascade has a map of its own, kept over frames, and drawn fresh each frame when there is no memory for it
    if (bCacheFar && (!State.CachedMap.IsValid() || State.CachedMap->Extent.width != static_cast<uint32>(Resolution)))
    {
        Device.ReleaseLater(MoveTemp(State.CachedMap));
        State.CachedCascade = {};
        TResult<TUniquePtr<FVulkanImage>> Map = Device.CreateImage(static_cast<uint32>(Resolution), static_cast<uint32>(Resolution), DepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Cached shadow map");
        if (Map.IsOk())
        {
            State.CachedMap = Map.StealValue();
            Device.AddTexture(*State.CachedMap);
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
        State.CachedCascade = {};
        if (State.CachedMap.IsValid() && State.CachedFrame + UnusedFrames < Frame)
        {
            Device.ReleaseLater(MoveTemp(State.CachedMap));
        }
    }

    // The others draw into the shared map
    const TArray<FShadowCascade> Cascades = bCasters ? FShadowCascades::Build(View, Aspect, bCacheFar) : TArray<FShadowCascade>();
    const int32 CascadeCount = FMath::Min(Cascades.Num(), MaxCascades);
    const int32 SharedCount = CascadeCount - (bCacheFar ? 1 : 0);
    if (SharedCount > 0)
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
    std::memcpy(Constants.Lights, Scene.Lights.GetData(), static_cast<size_t>(LightCount) * sizeof(FDrawLight));
    for (int32 Index = 0; Index < CascadeCount; ++Index)
    {
        // The shared map's tiles may be larger than this view's cascades, which then use the top-left part of each; the cached map is one tile
        const bool bOwnMap = Index >= SharedCount;
        const FVulkanImage& Map = bOwnMap ? *State.CachedMap : *ShadowMap;
        const float MapSide = static_cast<float>(Map.Extent.width);
        const float TileSide = bOwnMap ? MapSide : MapSide * 0.5f;
        FCascadeConstants& Cascade = Constants.Cascades[Index];
        std::memcpy(Cascade.ViewProjection, Cascades[Index].ViewProjection.M, sizeof(Cascade.ViewProjection));
        const float Tile[4] = {static_cast<float>(Index % 2) * TileSide / MapSide, static_cast<float>(Index / 2) * TileSide / MapSide, static_cast<float>(Resolution) / MapSide, static_cast<float>(Resolution) / MapSide};
        const float OwnTile[4] = {0.0f, 0.0f, 1.0f, 1.0f};
        std::memcpy(Cascade.Tile, bOwnMap ? OwnTile : Tile, sizeof(Tile));
        Cascade.TexelSize = Cascades[Index].TexelSize;
        Cascade.DepthPerCentimeter = 1.0f / FMath::Max(Cascades[Index].DepthRange, 1.0f);
        Cascade.TileTexel = 1.0f / static_cast<float>(Resolution);
        Cascade.TextureIndex = Map.TextureIndex;
        Cascade.Kept = bOwnMap ? 1u : 0u;
        Cascade.SplitDistance = Cascades[Index].SplitDistance;
    }

    // The meshes, grouped into draws, with a set of draws for every cascade; the casters' hashes are summed in each region of the cached map
    uint64 Sums[FShadowCascades::RegionCount] = {};
    const TArray<FBatch> Batches = WriteInstances(Scene, State, Slot, 1 + CascadeCount, bCacheFar ? &Cascades[SharedCount] : nullptr, Sums);

    // The cached map is drawn whole when its key changed or it is new; else only where the sums changed, as one rectangle around those regions
    FShadowMapArea CachedArea;
    uint64 DrawnRegions = 0;
    if (bCacheFar)
    {
        const uint64 Changed = FShadowCascades::HasSameKey(State.CachedCascade, Cascades[SharedCount]) ? FShadowCascades::GetChangedRegions(State.RegionSums, Sums) : ~0ull;
        CachedArea = FShadowCascades::GetRegionArea(Changed, Resolution, DrawnRegions);
        Constants.Cascades[SharedCount].RedrawnRegions[0] = static_cast<uint32>(DrawnRegions);
        Constants.Cascades[SharedCount].RedrawnRegions[1] = static_cast<uint32>(DrawnRegions >> 32);
    }
    FVulkanBuffer& ConstantBuffer = *State.Constants[Slot];
    std::memcpy(ConstantBuffer.Mapped, &Constants, sizeof(Constants));
    vmaFlushAllocation(Device.GetAllocator(), ConstantBuffer.Allocation, 0, VK_WHOLE_SIZE);
    const int32 CachedRegions = std::popcount(DrawnRegions);
    const bool bDrawCached = CachedRegions > 0;
    const bool bWholeCached = CachedRegions == FShadowCascades::RegionCount;
    const int32 DrawnCount = SharedCount + (bDrawCached ? 1 : 0);

    // Then culled on the GPU, for the camera and each cascade drawn: each view's draws show only the instances it sees
    Frames.BeginZone(Commands, "GPU.Scene");
    if (!Batches.IsEmpty())
    {
        Frames.BeginZone(Commands, "GPU.Culling");
        FCullView* const CullViews = static_cast<FCullView*>(State.CullViews[Slot]->Mapped);
        // The camera picks each mesh's level of detail by its size on screen; the cascades drawn each frame use the camera's, so a mesh shadows itself at the level it shows
        const bool bPerspective = Scene.View.Projection == ECameraProjection::Perspective;
        FCullView Camera{.ShadowsOnly = 0, .MinRadius = 0.0f, .LodScale = Scene.LodScale * Scene.LodBiasScale, .LodPerspective = bPerspective ? 1u : 0u, .PlaneCount = 6};
        float CameraPlanes[6][4];
        FRenderViews::GetCullPlanes(Scene.View, Scene.ViewProjection, CameraPlanes);
        std::memcpy(Camera.Planes, CameraPlanes, sizeof(CameraPlanes));
        CullViews[0] = Camera;
        for (int32 Index = 0; Index < DrawnCount; ++Index)
        {
            FCullView& Cascade = CullViews[1 + Index];
            Cascade = Camera;
            Cascade.ShadowsOnly = 1;
            Cascade.MinRadius = FShadowCascades::GetMinCasterRadius(Cascades[Index]);
            if (Index < SharedCount && bPerspective)
            {
                // A cascade drawn each frame shades only its part of the view, and the part before it, which blends into it at its edges; its casters lie in those parts swept toward
                // the sun. The planes leave room for the filter and for surfaces moved along their normals
                const float Near = Index >= 2 ? Cascades[Index - 2].SplitDistance : FMath::Max(View.NearClip, 1.0f);
                FVector Corners[8];
                FShadowCascades::GetSliceCorners(View, Aspect, Near, Cascades[Index].SplitDistance, Corners);
                const float Margin = (static_cast<float>(FShadowCascades::EdgeTexels) + FMath::Max(View.Shadows.NormalBias, 0.0f)) * Cascades[Index].TexelSize;
                Cascade.PlaneCount = static_cast<uint32>(FShadowCascades::GetCasterPlanes(Corners, -Sun, Margin, Cascade.Planes));
            }
            else
            {
                // Casters between the sun and the box still cast, so the plane on the sun's side is left open. A part of the cached map sees only the casters of its rectangle
                const bool bPart = Index == SharedCount && !bWholeCached;
                const FMatrix44 ViewProjection = bPart ? FShadowCascades::GetAreaViewProjection(Cascades[Index], CachedArea, Resolution) : Cascades[Index].ViewProjection;
                float Box[6][4];
                ViewProjection.GetViewPlanes(Box);
                const float Open[4] = {0.0f, 0.0f, 0.0f, 1.0f};
                std::memcpy(Box[4], Open, sizeof(Open));
                std::memcpy(Cascade.Planes, Box, sizeof(Box));
            }

            // The kept cascade outlives the camera's moves, so it picks levels by a caster's size in its own map
            if (Index == SharedCount)
            {
                Cascade.LodScale = Scene.LodBiasScale / FMath::Max(Cascades[Index].HalfWidth, 1.0f);
                Cascade.LodPerspective = 0;
            }
        }
        vmaFlushAllocation(Device.GetAllocator(), State.CullViews[Slot]->Allocation, 0, VK_WHOLE_SIZE);
        // The camera's count starts at zero in GPU memory
        FVulkanBuffer* Counter = State.VisibleCounter.Get();
        if (Counter != nullptr)
        {
            const FGpuAccess Cleared[] = {{.Buffer = Counter, .Use = EGpuUse::TransferWrite}};
            FVulkanBarriers::Use(Commands, Frame, Cleared);
            vkCmdFillBuffer(Commands, Counter->Buffer, 0, sizeof(FCullCounts), 0);
        }
        FGpuAccess Culled[] = {{.Buffer = State.DrawCommands[Slot].Get(), .Use = EGpuUse::ShaderWrite}, {.Buffer = State.Visible[Slot].Get(), .Use = EGpuUse::ShaderWrite}, {.Buffer = Counter, .Use = EGpuUse::ShaderWrite}};
        FVulkanBarriers::Use(Commands, Frame, TArrayView<const FGpuAccess>(Culled, Counter != nullptr ? 3 : 2));
        const FCullConstants Cull{
            .Instances = State.Instances[Slot]->Address,
            .Commands = State.DrawCommands[Slot]->Address,
            .Visible = State.Visible[Slot]->Address,
            .Views = State.CullViews[Slot]->Address,
            .Count = static_cast<uint32>(Scene.Meshes.Num()),
            .BatchCount = static_cast<uint32>(Batches.Num()),
            .Counts = Counter != nullptr ? Counter->Address : 0,
        };
        BindPipeline(Commands, CullPipeline);
        PushConstants(Commands, &Cull, sizeof(Cull));
        vkCmdDispatch(Commands, (Cull.Count + 63) / 64, static_cast<uint32>(1 + DrawnCount), 1);
        // The counts copied out, for the CPU to read once the frame is done
        if (Counter != nullptr)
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
        Frames.EndZone(Commands);
        if (DrawnCount > 0)
        {
            Frames.BeginZone(Commands, "GPU.Shadows");
            if (SharedCount > 0)
            {
                RecordShadows(Commands, Frames, State, Slot, Batches, TArrayView<const FShadowCascade>(Cascades.GetData(), SharedCount), 0, 1, *ShadowMap, 2, Resolution, {{0, 0}, ShadowMap->Extent}, Frame);
            }
            if (bDrawCached)
            {
                const VkRect2D Area{{CachedArea.Left, CachedArea.Top}, {static_cast<uint32>(CachedArea.Width), static_cast<uint32>(CachedArea.Height)}};
                RecordShadows(Commands, Frames, State, Slot, Batches, TArrayView<const FShadowCascade>(&Cascades[SharedCount], 1), SharedCount, 1 + SharedCount, *State.CachedMap, 1, Resolution, Area, Frame);
                Frames.CountShadowRegions(CachedRegions);
                State.CachedCascade = Cascades[SharedCount];
                std::memcpy(State.RegionSums, Sums, sizeof(Sums));
            }
            Frames.EndZone(Commands);
        }
    }

    Frames.BeginZone(Commands, "GPU.Meshes");
    FGpuAccess MeshAccesses[7] = {{.Image = Set.Light.Get(), .Use = EGpuUse::ColorTarget}, {.Image = Set.Depth.Get(), .Use = EGpuUse::DepthTarget}, {.Buffer = State.Exposure.Get(), .Use = EGpuUse::ShaderRead}};
    int32 MeshAccessCount = 3;
    if (!Batches.IsEmpty())
    {
        MeshAccesses[MeshAccessCount++] = {.Buffer = State.DrawCommands[Slot].Get(), .Use = EGpuUse::IndirectRead};
        MeshAccesses[MeshAccessCount++] = {.Buffer = State.Visible[Slot].Get(), .Use = EGpuUse::ShaderRead};
    }
    if (SharedCount > 0)
    {
        MeshAccesses[MeshAccessCount++] = {.Image = ShadowMap.Get(), .Use = EGpuUse::ShaderRead};
    }
    if (bCacheFar)
    {
        MeshAccesses[MeshAccessCount++] = {.Image = State.CachedMap.Get(), .Use = EGpuUse::ShaderRead};
    }
    FVulkanBarriers::Use(Commands, Frame, TArrayView<const FGpuAccess>(MeshAccesses, MeshAccessCount));
    const VkRenderingAttachmentInfo ColorAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Set.Light->View,
        .imageLayout = VK_IMAGE_LAYOUT_COLOR_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
        .storeOp = VK_ATTACHMENT_STORE_OP_STORE,
        .clearValue = {.color = {.float32 = {0.0f, 0.0f, 0.0f, 0.0f}}},
    };
    const VkRenderingAttachmentInfo DepthAttachment{
        .sType = VK_STRUCTURE_TYPE_RENDERING_ATTACHMENT_INFO,
        .imageView = Set.Depth->View,
        .imageLayout = VK_IMAGE_LAYOUT_DEPTH_ATTACHMENT_OPTIMAL,
        .loadOp = VK_ATTACHMENT_LOAD_OP_CLEAR,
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
    const int32 ViewPipeline = GetMeshPipeline(View.ViewMode);
    if (!Batches.IsEmpty())
    {
        BindPipeline(Commands, ViewPipeline);
        const FMeshConstants Draw{
            .Scene = ConstantBuffer.Address,
            .Exposure = State.Exposure->Address,
            .Instances = State.Instances[Slot]->Address,
            .Visible = State.Visible[Slot]->Address,
            .Materials = Device.GetMaterialBuffer().Address,
        };
        PushConstants(Commands, &Draw, sizeof(Draw));
    }
    DrawBatches(Commands, Frames, State, Slot, Batches, 0, ViewPipeline);
    vkCmdEndRendering(Commands);
    Frames.EndZone(Commands);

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
    State.ProbePixels[Slot].Reset();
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

    // The shapes over the scene, for the target's drawing
    if (!Scene.Shapes.IsEmpty())
    {
        const uint64 Bytes = static_cast<uint64>(Scene.Shapes.Num()) * sizeof(FDrawShape);
        Reserve(State.Shapes[Slot], Bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Shapes");
        std::memcpy(State.Shapes[Slot]->Mapped, Scene.Shapes.GetData(), Bytes);
        vmaFlushAllocation(Device.GetAllocator(), State.Shapes[Slot]->Allocation, 0, VK_WHOLE_SIZE);
    }

    // What the tonemap and the shapes read, ready before the target's drawing starts
    const FGpuAccess Composited[] = {{.Image = Set.Light.Get(), .Use = EGpuUse::ShaderRead}, {.Image = Set.Depth.Get(), .Use = EGpuUse::ShaderRead}, {.Buffer = State.Exposure.Get(), .Use = EGpuUse::ShaderRead}};
    FVulkanBarriers::Use(Commands, Frame, Composited);
    Frames.EndZone(Commands);
}

void MVulkanScene::RecordShadows(VkCommandBuffer Commands, MVulkanFrames& Frames, FViewState& State, int32 Slot, TArrayView<const FBatch> Batches, TArrayView<const FShadowCascade> Cascades, int32 FirstCascade, int32 FirstView, FVulkanImage& Map, int32 TilesAcross, int32 Resolution, VkRect2D Area, uint64 Frame)
{
    // Drawing a part of a map keeps the rest, which must have been drawn before
    const bool bWhole = Area.offset.x == 0 && Area.offset.y == 0 && Area.extent.width == Map.Extent.width && Area.extent.height == Map.Extent.height;
    ENGINE_CHECKF(bWhole || Map.LastUse != EGpuUse::None, "A part of a shadow map is drawn before the whole of it.");

    // Each cascade timed on its own
    static constexpr const char* CascadeZones[MaxCascades] = {"GPU.Shadows.0", "GPU.Shadows.1", "GPU.Shadows.2", "GPU.Shadows.3"};
    const FGpuAccess Drawn[] = {{.Image = &Map, .Use = EGpuUse::DepthTarget}, {.Buffer = State.DrawCommands[Slot].Get(), .Use = EGpuUse::IndirectRead}, {.Buffer = State.Visible[Slot].Get(), .Use = EGpuUse::ShaderRead}};
    FVulkanBarriers::Use(Commands, Frame, Drawn);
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
        .renderArea = Area,
        .layerCount = 1,
        .pDepthAttachment = &DepthAttachment,
    };
    vkCmdBeginRendering(Commands, &Rendering);
    BindPipeline(Commands, ShadowPipeline);
    const int32 TileSide = static_cast<int32>(Map.Extent.width) / TilesAcross;
    for (int32 Cascade = 0; Cascade < Cascades.Num(); ++Cascade)
    {
        Frames.BeginZone(Commands, CascadeZones[FirstCascade + Cascade]);
        const int32 Left = (Cascade % TilesAcross) * TileSide;
        const int32 Top = (Cascade / TilesAcross) * TileSide;
        const VkViewport Viewport{static_cast<float>(Left), static_cast<float>(Top), static_cast<float>(Resolution), static_cast<float>(Resolution), 0.0f, 1.0f};
        const int32 ScissorLeft = FMath::Max(Left, Area.offset.x);
        const int32 ScissorTop = FMath::Max(Top, Area.offset.y);
        const int32 ScissorRight = FMath::Min(Left + Resolution, Area.offset.x + static_cast<int32>(Area.extent.width));
        const int32 ScissorBottom = FMath::Min(Top + Resolution, Area.offset.y + static_cast<int32>(Area.extent.height));
        const VkRect2D Scissor{{ScissorLeft, ScissorTop}, {static_cast<uint32>(FMath::Max(ScissorRight - ScissorLeft, 0)), static_cast<uint32>(FMath::Max(ScissorBottom - ScissorTop, 0))}};
        vkCmdSetViewport(Commands, 0, 1, &Viewport);
        vkCmdSetScissor(Commands, 0, 1, &Scissor);
        FShadowConstants Constants{.ViewProjection = {}, .Instances = State.Instances[Slot]->Address, .Visible = State.Visible[Slot]->Address};
        std::memcpy(Constants.ViewProjection, Cascades[Cascade].ViewProjection.M, sizeof(Constants.ViewProjection));
        PushConstants(Commands, &Constants, sizeof(Constants));

        // The cascade's draws follow the camera's and those of the views before it
        DrawBatches(Commands, Frames, State, Slot, Batches, (FirstView + Cascade) * Batches.Num(), ShadowPipeline);
        Frames.EndZone(Commands);
    }
    Frames.CountCascades(Cascades.Num());
    vkCmdEndRendering(Commands);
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

int32 MVulkanScene::GetRunEnd(TArrayView<const FBatch> Batches, int32 Start, bool bPositions)
{
    // The batches are sorted by page, then by state, so a page's draws lie side by side, and within it those of each state
    static constexpr int32 MostDrawsPerCall = 65535;
    const FBatch& First = Batches[Start];
    int32 End = Start + 1;
    while (End < Batches.Num() && End - Start < MostDrawsPerCall && Batches[End].Page == First.Page && (bPositions || Batches[End].State == First.State))
    {
        ++End;
    }
    return End;
}

void MVulkanScene::DrawBatches(VkCommandBuffer Commands, MVulkanFrames& Frames, const FViewState& State, int32 Slot, TArrayView<const FBatch> Batches, int32 FirstCommand, int32 Pipeline) const
{
    const VkDeviceSize Offsets[] = {0, 0};
    const bool bPositions = Pipeline == ShadowPipeline;
    int32 Bound = Pipeline;
    int32 Start = 0;
    while (Start < Batches.Num())
    {
        const FBatch& First = Batches[Start];
        const int32 End = GetRunEnd(Batches, Start, bPositions);
        if (!bPositions)
        {
            // Push constants stay across pipelines of the same layout. The debug entry cuts out by
            // itself. A mirrored mesh's triangles wind the other way, so its front faces do too
            const int32 RunPipeline = Pipeline == MeshPipeline && (First.State & FDrawMesh::StateMasked) != 0 ? MaskedMeshPipeline : Pipeline;
            if (RunPipeline != Bound)
            {
                BindPipeline(Commands, RunPipeline);
                Bound = RunPipeline;
            }
            vkCmdSetCullMode(Commands, (First.State & FDrawMesh::StateTwoSided) != 0 ? VK_CULL_MODE_NONE : VK_CULL_MODE_BACK_BIT);
            vkCmdSetFrontFace(Commands, (First.State & FDrawMesh::StateMirrored) != 0 ? VK_FRONT_FACE_CLOCKWISE : VK_FRONT_FACE_COUNTER_CLOCKWISE);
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

    // Each shape is a quad the shader builds: six corners
    if (Scene.Shapes.IsEmpty())
    {
        return;
    }
    const FVector Right = Scene.View.Rotation.RotateVector(FVector::Right());
    const FVector Up = Scene.View.Rotation.RotateVector(FVector::Up());
    FShapeConstants Shapes{
        .ViewProjection = {},
        .Right = {Right.X, Right.Y, Right.Z, 0.0f},
        .Up = {Up.X, Up.Y, Up.Z, 0.0f},
        .Shapes = State->Shapes[State->LastFrame % 2]->Address,
        .ViewportPosition = {Scene.ViewportPosition.X, Scene.ViewportPosition.Y},
        .ViewportSize = {Viewport.width, Viewport.height},
        .DepthTexture = Set->Depth->TextureIndex,
        .Orthographic = Scene.View.Projection == ECameraProjection::Perspective ? 0u : 1u,
    };
    std::memcpy(Shapes.ViewProjection, Scene.ViewProjection.M, sizeof(Shapes.ViewProjection));
    BindPipeline(Commands, ShapesPipeline);
    PushConstants(Commands, &Shapes, sizeof(Shapes));
    vkCmdDraw(Commands, 6, static_cast<uint32>(Scene.Shapes.Num()), 0, 0);
    Frames.CountDraws(1);
}

TArray<MVulkanScene::FBatch> MVulkanScene::WriteInstances(const FDrawScene& Scene, FViewState& State, int32 Slot, int32 ViewCount, const FShadowCascade* Cached, TArrayView<uint64> OutSums)
{
    ENGINE_TRACE_SCOPE("Render.Instances");
    const int32 Count = Scene.Meshes.Num();
    TArray<FBatch> Batches;
    if (Count == 0)
    {
        return Batches;
    }

    // Instances of the same run of the same mesh side by side, so each run is one draw; the runs of
    // each page side by side, so a pass that ignores the state draws a page in one call, and within
    // a page the runs of each state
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
        if (A.Page != B.Page)
        {
            return A.Page < B.Page;
        }
        if (A.State != B.State)
        {
            return A.State < B.State;
        }
        return A.FirstIndex < B.FirstIndex;
    });

    const uint64 Lists = static_cast<uint64>(ViewCount);
    Reserve(State.Instances[Slot], static_cast<uint64>(Count) * sizeof(FInstanceData), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Instances");
    Reserve(State.Visible[Slot], Lists * static_cast<uint64>(Count) * sizeof(uint32), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Visible instances");
    Reserve(State.DrawCommands[Slot], Lists * static_cast<uint64>(Count) * sizeof(FDrawCommand), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_INDIRECT_BUFFER_BIT, true, "Draws");
    FInstanceData* const Instances = static_cast<FInstanceData*>(State.Instances[Slot]->Mapped);
    FDrawCommand* const Draws = static_cast<FDrawCommand*>(State.DrawCommands[Slot]->Mapped);
    for (int32 Position = 0; Position < Count; ++Position)
    {
        const FDrawMesh& Mesh = Scene.Meshes[Order[Position]];
        // Compared with its own copy: the draws' memory is for the GPU, and reading it back is slow
        const bool bNewBatch = Batches.IsEmpty() || Batches.Last().Page != Mesh.Page || Batches.Last().FirstIndex != Mesh.FirstIndex || Batches.Last().State != Mesh.State;
        if (bNewBatch)
        {
            Draws[Batches.Num()] = {.IndexCount = Mesh.IndexCount, .InstanceCount = 0, .FirstIndex = Mesh.FirstIndex, .VertexOffset = Mesh.VertexOffset, .FirstInstance = static_cast<uint32>(Position), .RunStart = 0, .DrawCount = 0, .Unused = 0};
            Batches.Add({.Page = Mesh.Page, .FirstIndex = Mesh.FirstIndex, .State = Mesh.State});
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
        const float Tint[3] = {Mesh.Tint.R, Mesh.Tint.G, Mesh.Tint.B};
        const float Sphere[4] = {Center.X, Center.Y, Center.Z, Mesh.BoundsRadius * LargestScale};
        std::memcpy(Instance.Tint, Tint, sizeof(Tint));
        std::memcpy(Instance.Sphere, Sphere, sizeof(Sphere));
        Instance.EmissiveScale = Mesh.EmissiveScale;
        Instance.Material = Mesh.Material;
        Instance.Cell = Mesh.Cell;
        Instance.Flags = (Mesh.bCastShadows ? InstanceCastsShadows : 0u) | ((Mesh.State & FDrawMesh::StateMirrored) != 0 ? InstanceMirrored : 0u) | (Mesh.bMoved ? InstanceMoved : 0u);
        Instance.Batch = static_cast<uint32>(Batches.Num() - 1);
        Instance.Id = Mesh.Id;
        Instance.Lod = static_cast<uint32>(Mesh.Lod) | static_cast<uint32>(Mesh.LodCount) << 8;

        // Each caster the cached map draws marks the regions it covers, so a caster that moves, comes or goes changes their sums
        if (Cached != nullptr && Mesh.bCastShadows && Sphere[3] >= FShadowCascades::GetMinCasterRadius(*Cached))
        {
            FShadowCascades::AddToRegions(OutSums, FShadowCascades::GetRegions(*Cached, Center, Sphere[3]), Mesh.ShadowHash);
        }
    }

    // Each draw knows the run it is issued in: the camera's runs split by state, the cascades' by page alone
    const int32 BatchCount = Batches.Num();
    for (int32 Start = 0; Start < BatchCount;)
    {
        const int32 End = GetRunEnd(Batches, Start, false);
        for (int32 Batch = Start; Batch < End; ++Batch)
        {
            Draws[Batch].RunStart = static_cast<uint32>(Start);
        }
        Start = End;
    }

    // Each other view has the same draws, with a visible list of its own after the camera's
    for (int32 View = 1; View < ViewCount; ++View)
    {
        for (int32 Batch = 0; Batch < BatchCount; ++Batch)
        {
            FDrawCommand& Copy = Draws[View * BatchCount + Batch];
            Copy = Draws[Batch];
            Copy.FirstInstance += static_cast<uint32>(View * Count);
        }
        for (int32 Start = 0; Start < BatchCount;)
        {
            const int32 End = GetRunEnd(Batches, Start, true);
            for (int32 Batch = Start; Batch < End; ++Batch)
            {
                Draws[View * BatchCount + Batch].RunStart = static_cast<uint32>(Start);
            }
            Start = End;
        }
    }
    vmaFlushAllocation(Device.GetAllocator(), State.Instances[Slot]->Allocation, 0, VK_WHOLE_SIZE);
    vmaFlushAllocation(Device.GetAllocator(), State.DrawCommands[Slot]->Allocation, 0, VK_WHOLE_SIZE);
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
        Device.ReleaseLater(MoveTemp(State.Instances[Slot]));
        Device.ReleaseLater(MoveTemp(State.DrawCommands[Slot]));
        Device.ReleaseLater(MoveTemp(State.Visible[Slot]));
        Device.ReleaseLater(MoveTemp(State.CullViews[Slot]));
        Device.ReleaseLater(MoveTemp(State.ProbeResults[Slot]));
        Device.ReleaseLater(MoveTemp(State.VisibleCounts[Slot]));
        Device.ReleaseLater(MoveTemp(State.Shapes[Slot]));
    }
    Device.ReleaseLater(MoveTemp(State.VisibleCounter));
    Device.ReleaseLater(MoveTemp(State.CachedMap));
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
        State.bCounted[Slot] = false;
        bCounted = true;
    }
    if (bCounted)
    {
        ENGINE_TRACE_COUNTER("Render.VisibleInstances", VisibleInstances);
        ENGINE_TRACE_COUNTER("Render.Triangles", Triangles);
        ENGINE_TRACE_COUNTER("Render.ShadowTriangles", ShadowTriangles);
        ENGINE_TRACE_COUNTER("Render.ShadowDraws", ShadowDraws);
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
            State.CachedCascade = {};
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
    static_assert(sizeof(FShadowConstants) <= PushConstantBytes && sizeof(FCullConstants) <= PushConstantBytes && sizeof(FExposureConstants) <= PushConstantBytes, "Push constants fit the layout");

    Pipelines[MeshPipeline] = {.Shader = "Mesh", .Vertex = "VertexMain", .Fragment = "FragmentMain", .Input = EVertexInput::Mesh, .Color = LightFormat, .Depth = DepthFormat, .Label = "Meshes"};
    Pipelines[MaskedMeshPipeline] = {.Shader = "Mesh", .Vertex = "VertexMain", .Fragment = "MaskedMain", .Input = EVertexInput::Mesh, .Color = LightFormat, .Depth = DepthFormat, .Label = "Masked meshes"};
    Pipelines[ShadowPipeline] = {.Shader = "Shadow", .Vertex = "VertexMain", .Input = EVertexInput::Position, .Depth = DepthFormat, .Label = "Shadows"};
    Pipelines[TonemapPipeline] = {.Shader = "Tonemap", .Vertex = "VertexMain", .Fragment = "FragmentMain", .Color = MVulkanFrames::ColorFormat, .Blend = EBlend::Over, .Label = "Tonemap"};
    Pipelines[DownsamplePipeline] = {.Shader = "Bloom", .Vertex = "VertexMain", .Fragment = "DownsampleMain", .Color = LightFormat, .Label = "Bloom down"};
    Pipelines[UpsamplePipeline] = {.Shader = "Bloom", .Vertex = "VertexMain", .Fragment = "UpsampleMain", .Color = LightFormat, .Blend = EBlend::Add, .Label = "Bloom up"};
    Pipelines[CullPipeline] = {.Shader = "Cull", .Compute = "CullMain", .Label = "Culling"};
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
    TResult<TUniquePtr<FVulkanImage>> Map = Device.CreateImage(Side, Side, DepthFormat, VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT | VK_IMAGE_USAGE_SAMPLED_BIT, "Shadow map");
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

#pragma once

#include "CoreMinimal.h"
#include "Rendering/Library/FShadowCascades.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/MVulkanFrames.h"

#include <volk.h>

// What the 3D scene keeps on the GPU between frames, and what one view's drawing shares between
// its passes in a frame

/** Frames a view, a scene's GPU copy or a kept shadow map may go unused before it is released */
inline constexpr uint64 UnusedSceneFrames = 120;

// What one view writes in one frame in flight, kept until that frame's slot comes round again
struct FVulkanViewSlot final
{
    /** The scene's constants */
    TUniquePtr<struct FVulkanBuffer> Constants;

    /** The draws, each batch's draw, and the sections each draw shows; the camera's draws first, then each
     *  cascade's */
    TUniquePtr<struct FVulkanBuffer> DrawCommands;
    TUniquePtr<struct FVulkanBuffer> BatchDraws;
    TUniquePtr<struct FVulkanBuffer> Visible;

    /** The views culling sees */
    TUniquePtr<struct FVulkanBuffer> CullViews;

    /** The lines, points and billboards over the scene, those that test depth first; how many, and how many test
     *  depth */
    TUniquePtr<struct FVulkanBuffer> Shapes;
    int32 ShapeCount = 0;
    uint32 TestedShapes = 0;

    /** Where the probe writes, the pixel it was asked for (unset for none), and the number it was asked under */
    TUniquePtr<struct FVulkanBuffer> ProbeResult;
    TOptional<FVector2> ProbePixel;
    uint32 ProbeRequest = 0;

    /** The culling counts copied out for the CPU, and whether this frame counted */
    TUniquePtr<struct FVulkanBuffer> VisibleCounts;
    bool bCounted = false;

    /** What occlusion culling's second pass reads */
    TUniquePtr<struct FVulkanBuffer> Occlusion;
};

// What the image of the clouds' shadow was made for, so it is made again only when that changes
struct FVulkanCloudShadowKey final
{
    /** Where its middle is, and how the light leans, as the shaders read them */
    FVector2 Middle;
    FVector2 Lean;

    /** The clouds' coverage, density, size, bottom and thickness */
    float Coverage = 0.0f;
    float Density = 0.0f;
    float Size = 0.0f;
    float Bottom = 0.0f;
    float Thickness = 0.0f;

    /** True when every part is the same */
    [[nodiscard]] bool operator==(const FVulkanCloudShadowKey&) const = default;
};

// What one view keeps from frame to frame
struct FVulkanViewState final
{
    /** The exposure */
    TUniquePtr<struct FVulkanBuffer> Exposure;

    /** What each frame in flight writes */
    FVulkanViewSlot Slots[FramesInFlight];

    /** The light last read back */
    TOptional<FLightProbe> Probe;

    /** Where culling counts the instances the camera sees and the triangles of every view, in GPU memory; none in
     *  Shipping */
    TUniquePtr<struct FVulkanBuffer> VisibleCounter;

    /** By primitive, whether the camera saw it: one read as last frame's answers while the other takes this frame's,
     *  swapped each frame */
    TUniquePtr<struct FVulkanBuffer> Seen[2];

    /** Which of Seen holds last frame's answers */
    int32 LastSeen = 0;

    /** True when Seen[LastSeen] holds the answers of this view's last frame for the instance scene SeenScene */
    bool bSeenValid = false;
    uint64 SeenScene = 0;

    /** The depth pyramid of occlusion culling, all levels one after another, and the view size it was made for */
    TUniquePtr<struct FVulkanBuffer> Pyramid;
    VkExtent2D PyramidSize = VkExtent2D();

    /** The view the pyramid was drawn from: eye-relative world space to clip space, and the eye relative to the world's
     *  origin */
    FMatrix44 PyramidViewProjection;
    FVector PyramidEye;

    /** The map of the farthest cascade's still casters, one tile, kept over frames and copied into the shared map each
     *  frame */
    TUniquePtr<struct FVulkanImage> CachedMap;

    /** What its cached map was last drawn for */
    MInstanceScene::FKeptMap Kept;

    /** The sky's tables: how much light gets through the air, the light scattered more than once, the light the ground gets
     *  from the sky, and the view of sky and ground around the eye; made the first time the view has a sky */
    TUniquePtr<struct FVulkanImage> SkyTransmittance;
    TUniquePtr<struct FVulkanImage> SkyScattering;
    TUniquePtr<struct FVulkanImage> SkyGroundLight;
    TUniquePtr<struct FVulkanImage> SkyView;

    /** The air its tables were made for; unset to make them again */
    TOptional<FRenderSky> SkyAir;

    /** How much of the light of the meshes comes through the clouds around the eye, and what it was made for; unset to make it
     *  again. Made the first time the view has clouds with shadows */
    TUniquePtr<struct FVulkanImage> CloudShadow;
    TOptional<FVulkanCloudShadowKey> CloudShadowKey;

    /** The last frame its farthest cascade was cached */
    uint64 CachedFrame = 0;

    /** True once its kept map could not be made: it then draws the farthest cascade every frame */
    bool bCachedMapFailed = false;

    /** The farthest cascade's cache key last frame */
    FShadowCascade LastKey;

    /** Seconds since the key last changed, and between its last two changes; large before any change */
    float SinceKeyChange = 1.0e9f;
    float BetweenKeyChanges = 1.0e9f;

    /** The target it is drawn into: its serial, 0 for the frame */
    uint64 TargetSerial = 0;

    /** The last frame it was drawn in */
    uint64 LastFrame = 0;
};

// The images a view uses only while it is drawn, shared by every view of their size
struct FVulkanSceneImages final
{
    /** Scene light and depth */
    TUniquePtr<struct FVulkanImage> Light;
    TUniquePtr<struct FVulkanImage> Depth;

    /** The bloom chain, each image half the size of the one before; made the first time a view blooms */
    TArray<TUniquePtr<struct FVulkanImage>> Bloom;

    /** The outline's mask; made the first time a view outlines */
    TUniquePtr<struct FVulkanImage> OutlineMask;

    /** The share of the picture that is fog in shadow, marched and then smoothed, half the size; made the first time a view has
     *  light shafts */
    TUniquePtr<struct FVulkanImage> MarchedShafts;
    TUniquePtr<struct FVulkanImage> Shafts;

    /** The clouds, marched and then smoothed, half the size; made the first time a view has clouds */
    TUniquePtr<struct FVulkanImage> MarchedClouds;
    TUniquePtr<struct FVulkanImage> Clouds;

    /** The last frame a view used them */
    uint64 LastFrame = 0;
};

// The night sky that every view with stars shares, made when a view first has some
struct FVulkanNightSky final
{
    /** The stars, as their shader reads them, and how many corners of triangles they are drawn with */
    TUniquePtr<struct FVulkanBuffer> Stars;
    uint32 StarCorners = 0;

    /** The picture of the Milky Way, and whether it is drawn */
    TUniquePtr<struct FVulkanImage> MilkyWay;
    bool bDrawn = false;
};

// The noise that the clouds of every view are made of, made when a view first has some
struct FVulkanCloudNoise final
{
    /** Where there are clouds and how tall, and the two volumes of their shapes, laid flat */
    TUniquePtr<struct FVulkanImage> Weather;
    TUniquePtr<struct FVulkanImage> Shape;
    TUniquePtr<struct FVulkanImage> Detail;

    /** Whether they are drawn */
    bool bDrawn = false;
};

// An instance scene's placed meshes in GPU memory, kept from frame to frame
struct FVulkanGpuScene final
{
    /** Its primitives and sections, by record */
    TUniquePtr<struct FVulkanBuffer> Primitives;
    TUniquePtr<struct FVulkanBuffer> Sections;

    /** What is sent to them, one per frame in flight */
    TUniquePtr<struct FVulkanBuffer> Staging[FramesInFlight];

    /** The last frame it was sent what changed in, and the last it was drawn in */
    uint64 UploadFrame = ~0ull;
    uint64 LastFrame = 0;
};

// What every pass of one view's drawing in one frame shares: the passes write through it into the view's state, its
// images and the frame's commands
struct FVulkanScenePass final
{
    /** The commands it is recorded into */
    VkCommandBuffer Commands = VK_NULL_HANDLE;

    /** The frame's recorder, which times and counts the passes; owned by the renderer */
    class MVulkanFrames* Frames = nullptr;

    /** The device, the meshes and materials drawn, and the scene's pipelines; owned by the renderer */
    class MVulkanDevice* Device = nullptr;
    const class MVulkanAssetStore* Meshes = nullptr;
    const class MVulkanScenePipelines* Pipelines = nullptr;

    /** The scene drawn; owned by the frame's draw list */
    const struct FDrawScene* Scene = nullptr;

    /** The view's own state, the images of its size, and the scene's GPU copy; owned by the scene renderer */
    FVulkanViewState* State = nullptr;
    FVulkanSceneImages* Images = nullptr;
    const FVulkanGpuScene* Gpu = nullptr;

    /** The stars and the Milky Way, and the noise of the clouds, that every view shares; owned by the scene renderer */
    FVulkanNightSky* NightSky = nullptr;
    FVulkanCloudNoise* CloudNoise = nullptr;

    /** The scene's batches in drawing order, each a draw in every view culling sees */
    TArrayView<const MInstanceScene::FBatch> Batches;

    /** The view's size, in pixels */
    VkExtent2D Size = VkExtent2D();

    /** The frame in flight's slot, and the frame's number */
    int32 Slot = 0;
    uint64 Frame = 0;

    /** True when the image of the clouds' shadow is made again this frame */
    bool bCloudShadowChanged = false;

    /** True when the camera's meshes are drawn in two passes, the second after occlusion culling */
    bool bTwoPasses = false;

    /** The culling view of the camera's second pass: after the camera's and every shadow view's */
    int32 SecondView = 0;

    /** What the view writes in this frame in flight */
    [[nodiscard]] FVulkanViewSlot& GetSlot() const { return State->Slots[Slot]; }

    /** The view's size as a vector, in pixels */
    [[nodiscard]] FVector2 GetViewSize() const
    {
        return FVector2(static_cast<float>(Size.width), static_cast<float>(Size.height));
    }
};

// The sun's shadows of one view in one frame: which cascades it draws and how
struct FVulkanShadowFrame final
{
    /** The cascades, nearest first, and how many of them are drawn; the kept one, if any, last */
    TArray<FShadowCascade> Cascades;
    int32 CascadeCount = 0;

    /** How many cascades are drawn whole into the shared map each frame: all but the kept one */
    int32 SharedCount = 0;

    /** Each cascade's side, in texels */
    int32 Resolution = 0;

    /** The view's width over its height */
    float Aspect = 1.0f;

    /** The direction the sunlight travels */
    FVector Sun;

    /** True when the farthest cascade's still casters are kept in the view's own map over frames */
    bool bCacheFar = false;

    /** The regions of the kept map drawn again this frame, as bits, how many, and the rectangle around them */
    uint64 DrawnRegions = 0;
    int32 CachedRegions = 0;
    FShadowMapArea CachedArea;

    /** True when the kept map is drawn again whole */
    bool bWholeCached = false;

    /** True when moving casters are drawn over the kept cascade */
    bool bDrawMoving = false;

    /** The level-of-detail error the kept map's still casters allow, in its texels */
    float KeptLodTexels = 0.0f;

    /** How many views culling sees for shadows: the shared cascades, the kept map's redrawn part, then its moving
     *  casters */
    int32 ViewCount = 0;

    /** The map every view draws its cascades into; owned by the scene renderer */
    struct FVulkanImage* Map = nullptr;
};

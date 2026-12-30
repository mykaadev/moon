#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Libraries/LShadowPagesLibrary.h"
#include "Rendering/Objects/MInstanceScene.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Objects/MVulkanFrames.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/FVulkanDetailRules.h"
#include "Rendering/Vulkan/Types/FVulkanPushMap.h"
#include "Rendering/Vulkan/Types/FVulkanWindGrids.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <volk.h>

// What the 3D scene keeps on the GPU between frames, and what one view's drawing shares

/** Frames a view, a scene's GPU copy or a view's shadow pages may go unused before it is released */
inline constexpr uint64 UnusedSceneFrames = 120;

// What one view writes in one frame in flight, kept until that frame's slot comes round again
struct FVulkanViewSlot final
{
    /** The scene's constants */
    TUniquePtr<FVulkanBuffer> Constants;

    /** The point and spot lights, the cells of their grid, and the lights each cell names */
    TUniquePtr<FVulkanBuffer> Lights;
    TUniquePtr<FVulkanBuffer> LightCells;
    TUniquePtr<FVulkanBuffer> LightNames;

    /** The scene values that materials read */
    TUniquePtr<FVulkanBuffer> Values;

    /** The draws, each batch's draw and the sections each draw shows; camera first, then shadows */
    TUniquePtr<FVulkanBuffer> DrawCommands;
    TUniquePtr<FVulkanBuffer> BatchDraws;
    TUniquePtr<FVulkanBuffer> Visible;

    /** Where each batch's triangles are in GPU memory */
    TUniquePtr<FVulkanBuffer> MeshSources;

    /** The views culling sees */
    TUniquePtr<FVulkanBuffer> CullViews;

    /** What each kind of thing gets in the camera's view, then in the shadow map */
    TUniquePtr<FVulkanBuffer> DetailRules;

    /** The wind, as FWindConstants; made the first time one blows */
    TUniquePtr<FVulkanBuffer> Wind;

    /** The new grids of what solid things change of the wind, on their way to FVulkanWindGrids */
    TUniquePtr<FVulkanBuffer> WindGrids;

    /** The shadow map's layout, and the casters that changed */
    TUniquePtr<FVulkanBuffer> ShadowPages;
    TUniquePtr<FVulkanBuffer> ChangedCasters;

    /** The lines, points and billboards over the scene: how many, and how many test depth */
    TUniquePtr<FVulkanBuffer> Shapes;
    int32 ShapeCount = 0;
    uint32 TestedShapes = 0;

    /** What shaders add to the shapes, as FShaderShapes, and whether one does in this frame; made the first time */
    TUniquePtr<FVulkanBuffer> ShaderShapes;
    bool bShaderShapes = false;

    /** The particles that the view sees and how each emitter's look; made the first time it sees some */
    TUniquePtr<FVulkanBuffer> Particles;
    TUniquePtr<FVulkanBuffer> ParticleGroups;

    /** What post processes read depth with; made the first time one asks */
    TUniquePtr<FVulkanBuffer> PostProcessScene;

    /** Where the probe writes, the pixel asked for, and the number it was asked under */
    TUniquePtr<FVulkanBuffer> ProbeResult;
    TOptional<FVector2> ProbePixel;
    uint32 ProbeRequest = 0;

    /** The place in the pixel that the probe's frame looked at; unset without smooth edges */
    TOptional<int32> ProbePlace;

    /** The color behind the scene of the probe's frame */
    FColor ProbeBackground;

    /** The culling counts copied out for the CPU, and whether this frame counted */
    TUniquePtr<FVulkanBuffer> VisibleCounts;
    bool bCounted = false;

    /** What occlusion culling's second pass reads */
    TUniquePtr<FVulkanBuffer> Occlusion;

    /** What the test of the scene's groups reads: FGroupWork */
    TUniquePtr<FVulkanBuffer> GroupWork;

    /** The group of each section, while the view shows the scene's groups */
    TUniquePtr<FVulkanBuffer> SectionGroups;

    /** What the culling of clusters reads: FClusterWork, and the bins its draws go into */
    TUniquePtr<FVulkanBuffer> ClusterWork;
    TUniquePtr<FVulkanBuffer> ClusterBins;

    /** The bins copied out for the CPU, and how many: what they took tells what the next frame needs */
    TUniquePtr<FVulkanBuffer> UsedBins;
    int32 UsedBinCount = 0;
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

// What the shadow pages of a view were last kept for
struct FVulkanShadowKey final
{
    /** The scene, its change serial, the light's direction, how far shadows reach, the levels and pages */
    uint64 Scene = 0;
    uint64 Changes = 0;
    FVector Sun;
    float Distance = 0.0f;
    int32 LevelCount = 0;
    int32 PageCount = 0;
    FShadowPageLevel Levels[LShadowPagesLibrary::MaxLevels];

};

// What one view keeps from frame to frame
struct FVulkanViewState final
{
public: // Functions
    /** Forgets what the frames before left, as if the view was new */
    void StartOver()
    {
        bStartsOver = true;
        bSeenValid = false;
        ShadowKey.Reset();
        SinceSunStep = LongAgo;
        BetweenSunSteps = LongAgo;
        HistoryFrames = 0;
        Turn = 0;
    }

public: // Variables
    /** Seconds that nothing waits for */
    static constexpr float LongAgo = 1.0e9f;

    /** The exposure */
    TUniquePtr<FVulkanBuffer> Exposure;

    /** What each frame in flight writes */
    FVulkanViewSlot Slots[FramesInFlight];

    /** The light last read back */
    TOptional<FLightProbe> Probe;

    /** Where culling counts the instances the camera sees and the triangles; none in Shipping */
    TUniquePtr<FVulkanBuffer> VisibleCounter;

    /** By primitive, whether the camera saw it; one buffer is last frame's, swapped each frame */
    TUniquePtr<FVulkanBuffer> Seen[2];

    /** By cluster of each placed mesh, a bit for whether the camera saw it; swapped with Seen */
    TUniquePtr<FVulkanBuffer> SeenClusters[2];

    /** The groups of the scene that the camera and the shadow pages may show, and what starts the test of their members */
    TUniquePtr<FVulkanBuffer> GroupTasks;
    TUniquePtr<FVulkanBuffer> GroupDispatch;

    /** What the GPU culls blocks of clusters with, then clusters: tasks or single clusters, and how many */
    TUniquePtr<FVulkanBuffer> BlockTasks;
    TUniquePtr<FVulkanBuffer> BlockDispatch;
    TUniquePtr<FVulkanBuffer> ClusterTasks;
    TUniquePtr<FVulkanBuffer> ClusterDispatch;
    TUniquePtr<FVulkanBuffer> SingleClusters;
    TUniquePtr<FVulkanBuffer> SingleDispatch;

    /** The draws of clusters that culling makes, what each copy of them shows, and what a debug view shows of them */
    TUniquePtr<FVulkanBuffer> ClusterDraws;
    TUniquePtr<FVulkanBuffer> ClusterPlaces;
    TUniquePtr<FVulkanBuffer> ClusterShown;

    /** For how many cluster draws, and tasks of the camera and of shadows, there is room. It grows with what the view asked for */
    uint64 ClusterRoom = 0;
    uint64 TaskRoom = 0;
    uint64 ShadowTaskRoom = 0;

    /** Which of Seen holds last frame's answers */
    int32 LastSeen = 0;

    /** True when Seen[LastSeen] holds the answers of this view's last frame */
    bool bSeenValid = false;
    uint64 SeenScene = 0;

    /** The depth pyramid of occlusion culling, and the view size it was made for */
    TUniquePtr<FVulkanBuffer> Pyramid;
    VkExtent2D PyramidSize = VkExtent2D();

    /** The view the pyramid was drawn from, and the eye relative to the world's origin */
    FMatrix44 PyramidViewProjection;
    FVector PyramidEye;

    /** The pool of shadow pages, what the GPU knows of them, and what it starts and draws for them */
    TUniquePtr<FVulkanImage> ShadowMap;
    TUniquePtr<FVulkanBuffer> ShadowMemory;
    TUniquePtr<FVulkanBuffer> ShadowArgs;

    /** The casters of each tile of shadow pages drawn, and how many */
    TUniquePtr<FVulkanBuffer> ShadowInstances;
    TUniquePtr<FVulkanBuffer> ShadowInstanceCount;

    /** What the shadow pages were kept for; unset to draw them all again */
    TOptional<FVulkanShadowKey> ShadowKey;

    /** The last frame it had shadows in */
    uint64 ShadowFrame = 0;

    /** The light's direction in steps last frame, and the seconds since its last step and between the last two */
    FVector SunStep;
    float SinceSunStep = LongAgo;
    float BetweenSunSteps = LongAgo;

    /** The sky's tables and the view around the eye; made the first time the view has a sky */
    TUniquePtr<FVulkanImage> SkyTransmittance;
    TUniquePtr<FVulkanImage> SkyScattering;
    TUniquePtr<FVulkanImage> SkyGroundLight;
    TUniquePtr<FVulkanImage> SkyView;

    /** The air its tables were made for; unset to make them again */
    TOptional<FRenderSky> SkyAir;

    /** How much of the meshes' light the clouds around the eye let through */
    TUniquePtr<FVulkanImage> CloudShadow;
    TOptional<FVulkanCloudShadowKey> CloudShadowKey;

    /** The smoothed picture of this frame and the last, which pixels show something thin, how many frames are in it, and of which scene */
    TUniquePtr<FVulkanImage> History[2];
    TUniquePtr<FVulkanImage> ThinMarks[2];

    /** How bright each tile of the picture was drawn, before the smoothing: a light that changes at once shows in all of them */
    TUniquePtr<FVulkanImage> LightTiles[2];
    int32 LastHistory = 0;
    uint32 HistoryFrames = 0;
    uint64 HistoryScene = 0;

    /** Which start of the views its frames are of, and whether this is the first frame of it, when the exposure does not adapt slowly */
    uint32 Start = 0;
    bool bStartsOver = false;

    /** How many frames it had since it started over, for what takes turns from frame to frame */
    uint32 Turn = 0;

    /** True when the view's edges are smoothed, and how far its picture is drawn aside, in pixels */
    bool bSmoothed = false;

    /** True when particles were drawn over a copy of the smoothed picture this frame */
    bool bLightHasParticles = false;
    FVector2 Shift;

    /** What the view was last drawn with, without the shift, and its eye; unset before its first frame */
    TOptional<FMatrix44> LastViewProjection;
    FVector LastEye;

    /** The wind it was last drawn with; unset for none */
    TOptional<FRenderWind> LastWind;

    /** What is pushed aside around it */
    FVulkanPushMap Pushes;

    /** What solid things change of the wind around it */
    FVulkanWindGrids WindGrids;

    /** Where FWindConstants is for the overlays that show the wind; zero while none is on, and without a wind */
    VkDeviceAddress ShownWind = 0;

    /** By primitive: what the wind does to it; made the first time one blows */
    TUniquePtr<FVulkanBuffer> SwayForces;

    /** By primitive: how the GPU moves it, as FGpuMovement; made the first time it does */
    TUniquePtr<FVulkanBuffer> Movements;

    /** The detail rules that it was last drawn with, those of the camera first */
    TArray<FGpuDetailRule> Rules;

    /** The shapes that shaders add; made the first time one does */
    TUniquePtr<FVulkanBuffer> ShaderShapes;

    /** The target it is drawn into: its serial, 0 for the frame */
    uint64 TargetSerial = 0;

    /** The last frame it was drawn in */
    uint64 LastFrame = 0;
};

// The images a view uses only while it is drawn, shared by every view of their size
struct FVulkanSceneImages final
{
    /** Scene light and depth */
    TUniquePtr<FVulkanImage> Light;
    TUniquePtr<FVulkanImage> Depth;

    /** Copies of the light and depth of what is solid, which water and glass show; made the first time a view has some */
    TUniquePtr<FVulkanImage> BehindLight;
    TUniquePtr<FVulkanImage> BehindDepth;

    /** The depth of the water alone; made the first time a view has both water and glass */
    TUniquePtr<FVulkanImage> WaterDepth;

    /** The visibility buffer: which triangle each pixel shows; made the first time a view needs it */
    TUniquePtr<FVulkanImage> Shown;

    /** The pixels that show materials made of nodes with their light, an FGraphPixels, and how much work each shader has; made the
     * first time there are such materials */
    TUniquePtr<FVulkanBuffer> GraphPixels;
    TUniquePtr<FVulkanBuffer> GraphDispatches;

    /** How far each pixel moved since last frame, in pixels; made the first time a view is smoothed */
    TUniquePtr<FVulkanImage> Velocity;

    /** What the views of the smoothing show, its history or its thin pixels; made on the first frame of one */
    TUniquePtr<FVulkanImage> SmoothingView;

    /** The bloom chain, each image half the size of the one before; made the first time a view blooms */
    TArray<TUniquePtr<FVulkanImage>> Bloom;

    /** The pictures the post processes read and write in turn, in the target's format; made on the first one */
    TUniquePtr<FVulkanImage> Post[2];

    /** The outline's mask; made the first time a view outlines */
    TUniquePtr<FVulkanImage> OutlineMask;

    /** The share of the picture that is fog in shadow, smoothed, half size; made on first shafts */
    TUniquePtr<FVulkanImage> MarchedShafts;
    TUniquePtr<FVulkanImage> Shafts;

    /** The clouds, marched and then smoothed, half the size; made the first time a view has clouds */
    TUniquePtr<FVulkanImage> MarchedClouds;
    TUniquePtr<FVulkanImage> Clouds;

    /** The tiles that casters are drawn into before their shadow pages are copied out; made on first shadows */
    TUniquePtr<FVulkanImage> ShadowTiles;

    /** The last frame a view used them */
    uint64 LastFrame = 0;
};

// The night sky that every view with stars shares, made when a view first has some
struct FVulkanNightSky final
{
    /** The stars, as their shader reads them, and how many corners of triangles they are drawn with */
    TUniquePtr<FVulkanBuffer> Stars;
    uint32 StarCorners = 0;

    /** The picture of the Milky Way, and whether it is drawn */
    TUniquePtr<FVulkanImage> MilkyWay;
    bool bDrawn = false;
};

// The noise that the clouds of every view are made of, made when a view first has some
struct FVulkanCloudNoise final
{
    /** Where there are clouds and how tall, and the two volumes of their shapes, laid flat */
    TUniquePtr<FVulkanImage> Weather;
    TUniquePtr<FVulkanImage> Shape;
    TUniquePtr<FVulkanImage> Detail;

    /** Whether they are drawn */
    bool bDrawn = false;
};

// An instance scene's placed meshes in GPU memory, kept from frame to frame
struct FVulkanGpuScene final
{
    /** Its primitives and sections, by record */
    TUniquePtr<FVulkanBuffer> Primitives;
    TUniquePtr<FVulkanBuffer> Sections;

    /** The groups of its sections */
    TUniquePtr<FVulkanBuffer> Groups;

    /** The primitives sent this frame as they were before it, by record; the others are old */
    TUniquePtr<FVulkanBuffer> LastPrimitives;

    /** What is sent to them, one per frame in flight */
    TUniquePtr<FVulkanBuffer> Staging[FramesInFlight];

    /** The bones of its meshes that follow a pose, one per frame in flight */
    TUniquePtr<FVulkanBuffer> Bones[FramesInFlight];

    /** The last frame it was sent what changed in, and the last it was drawn in */
    uint64 UploadFrame = ~0ull;
    uint64 LastFrame = 0;
};

// The room one view's cluster culling has in one frame
struct FVulkanClusterPlan final
{
    /** The bins, one per run of draws with clusters, and per run that casts shadows; then one for the tasks that did not fit */
    TArray<struct FClusterBin> Bins;

    /** By draw of every view in order: the bin of the run it starts, or -1 */
    TArray<int32> RunBins;

    /** How many cluster draws, tasks and single clusters there is room for */
    uint32 DrawCapacity = 0;
    uint32 TaskCapacity = 0;
    uint32 SingleCapacity = 0;

    /** How many of the tasks shadows may take */
    uint32 ShadowTaskCapacity = 0;

    /** How many casters in shadow pages there is room for: each counts once per tile */
    uint32 ShadowCapacity = 0;

    /** True when some mesh is drawn in clusters */
    bool bClusters = false;

    /** Where the clusters' sections start in the list of visible sections */
    uint32 FirstVisible = 0;

    /** True when culling makes draws of its own: of clusters, or into shadow pages */
    [[nodiscard]] bool HasBins() const { return !RunBins.IsEmpty(); }
};

// What every pass of one view's drawing in one frame shares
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

    /** The view's own state, the images of its size, and the scene's GPU copy */
    FVulkanViewState* State = nullptr;
    FVulkanSceneImages* Images = nullptr;
    const FVulkanGpuScene* Gpu = nullptr;

    /** The stars, the Milky Way and the cloud noise that every view shares */
    FVulkanNightSky* NightSky = nullptr;
    FVulkanCloudNoise* CloudNoise = nullptr;

    /** The scene's batches in drawing order, each a draw in every view culling sees */
    TArrayView<const MInstanceScene::FBatch> Batches;

    /** The room for clusters in this frame */
    FVulkanClusterPlan Clusters;

    /** The view's size, in pixels */
    VkExtent2D Size = VkExtent2D();

    /** Eye-relative world space to clip space, as this frame's depth is drawn: moved aside for a smoothed view */
    FMatrix44 ViewProjection;

    /** The ray through the middle of the picture, moved aside the same way */
    FVector Forward;

    /** The frame in flight's slot, and the frame's number */
    int32 Slot = 0;
    uint64 Frame = 0;

    /** True when the image of the clouds' shadow is made again this frame */
    bool bCloudShadowChanged = false;

    /** True when the camera's meshes are drawn in two passes, the second after occlusion culling */
    bool bTwoPasses = false;

    /** True when water is in view, which is drawn after everything solid */
    bool bWater = false;

    /** The draws of the glass in view, which is drawn after everything solid too, the farthest first */
    TArray<int32> Glass;

    /** The camera's second set of draws: after its first and that of the shadow pages */
    int32 SecondView = 0;

    /** Where FWindConstants is, zero when nothing sways, and the wind when the view was last drawn */
    VkDeviceAddress Wind = 0;
    TOptional<FRenderWind> LastWind;

    /** Where the scene values are that materials read, as FDrawSceneValue; zero when no material reads one */
    VkDeviceAddress Values = 0;

    /** Where it is what the wind does to each primitive, as FGpuSwayForce; zero when nothing sways */
    VkDeviceAddress SwayForces = 0;

    /** Where it is how the GPU moves each primitive, as FGpuMovement; zero when it moves none */
    VkDeviceAddress Movements = 0;

    /** Whether something that the GPU moves is not where it was, and whether it can be anywhere else, without a movement that tells how
     * far. Set by whatever moves it */
    bool bMovesOnGpu = false;
    bool bLostOnGpu = false;

    /** What each kind of thing gets in the camera's view and in the shadow map, and whether that of the shadows changed */
    FVulkanDetailRules CameraRules;
    FVulkanDetailRules ShadowRules;
    bool bNewShadowRules = false;

    /** How many levels of shadow pages culling sees, 0 without shadows */
    int32 ShadowLevels = 0;

    /** How many groups of sections the scene has, and how many primitive records, free ones too */
    int32 GroupCount = 0;
    int32 PrimitiveCount = 0;

    /** True when water or glass is in view */
    [[nodiscard]] bool HasSeeThrough() const { return bWater || !Glass.IsEmpty(); }

    /** True when both are, so that some of the glass may lie behind the water */
    [[nodiscard]] bool HasGlassAndWater() const { return bWater && !Glass.IsEmpty(); }

    /** Binds the pipeline Pipeline, the one for a wind when something in the scene sways in it */
    void Bind(EScenePipeline Pipeline) const { Pipelines->Bind(Commands, Pipeline, Wind != 0); }

    /** What the view writes in this frame in flight */
    [[nodiscard]] FVulkanViewSlot& GetSlot() const { return State->Slots[Slot]; }

    /** The light that the picture is made from: smoothed when the view is, with the particles over it */
    [[nodiscard]] FVulkanImage& GetLight() const
    {
        return State->bSmoothed && !State->bLightHasParticles ? *State->History[State->LastHistory] : *Images->Light;
    }

    /** How far the picture is drawn aside, as a share of its size */
    [[nodiscard]] FVector2 GetShift() const
    {
        return FVector2(State->Shift.X / static_cast<float>(Size.width), State->Shift.Y / static_cast<float>(Size.height));
    }

    /** The view's size as a vector, in pixels */
    [[nodiscard]] FVector2 GetViewSize() const
    {
        return FVector2(static_cast<float>(Size.width), static_cast<float>(Size.height));
    }
};

// The sun's shadows of one view in one frame
struct FVulkanShadowFrame final
{
    /** True when the view has shadows; the rest holds only then, but for the light's direction */
    bool bDrawn = false;

    /** The direction the sunlight travels */
    FVector Sun;

    /** How many levels of pages and how many pages there are */
    int32 LevelCount = 0;
    int32 PageCount = 0;

    /** How many casters changed, and whether the GPU moves others */
    int32 ChangedCount = 0;
    bool bMovesOnGpu = false;

    /** True when no page of last frame holds, when nothing of it does, and when the light turned */
    bool bForgetPages = false;
    bool bForgetAll = false;
    bool bTurned = false;

    /** Where FShadowPageConstants is */
    VkDeviceAddress Pages = 0;
};

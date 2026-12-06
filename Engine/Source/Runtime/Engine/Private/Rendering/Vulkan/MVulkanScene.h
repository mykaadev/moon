#pragma once

#include "CoreMinimal.h"
#include "Rendering/Library/FShadowCascades.h"
#include "Rendering/MInstanceScene.h"
#include "Rendering/RenderingTypes.h"

#include <volk.h>

// The GPU side of 3D scenes: the placed meshes kept in GPU memory and sent only where they
// changed, the sun's cascaded shadow maps, meshes lit in physical units into an image of scene
// light with depth, the exposure measured from it, the bloom spread from it, and the tonemapped
// result drawn into a target. Each view keeps its own exposure and buffers from frame to frame;
// views of one size share their short-lived images, and every view shares one shadow map
class MVulkanScene final
{
public: // Functions
    /** The pipelines for Device */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanScene>> Create(class MVulkanDevice& InDevice);

    /** Waits for the GPU, then releases everything */
    ~MVulkanScene();

    MVulkanScene(const MVulkanScene&) = delete;
    MVulkanScene& operator=(const MVulkanScene&) = delete;

    /** Draws Scene's shadows and meshes, measures its exposure and spreads its bloom, for the view ViewKey drawn into the target TargetSerial, in frame Frame; Frames times each pass. Recorded outside any rendering */
    void Record(VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, uint64 ViewKey, uint64 TargetSerial, uint64 Frame);

    /** Draws the tonemapped scene of the view ViewKey over the target, then its shapes that test depth; Frames counts the draws. Recorded inside the target's rendering, after Record */
    void Composite(VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, uint64 ViewKey);

    /** Draws the shapes of the view ViewKey that show on top, over the target's 2D drawing; Frames counts the draws. Recorded inside the target's rendering, after its 2D drawing */
    void DrawForeground(VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, uint64 ViewKey);

    /** Copies Shapes into Out, those that test depth first and those on top after them, each in its order; gives how many test depth */
    static uint32 WriteShapes(TArrayView<const struct FDrawShape> Shapes, struct FDrawShape* Out);

    /** True when Scene has nothing to light, as it has no meshes: it then only clears its depth and draws its shapes over the target's own background, and its exposure holds still */
    [[nodiscard]] static bool IsEmpty(const struct FDrawScene& Scene);

    /** Releases the state of views that were not drawn for a while, and the images no view used in the last frame */
    void ReleaseUnused(uint64 Frame);

    /** Reads what the GPU wrote in the frame slot Slot, which has finished: the light that probes asked for */
    void ReadFinished(int32 Slot);

    /** The light last read back from a scene drawn into the target TargetSerial; unset before the first */
    [[nodiscard]] TOptional<FLightProbe> GetLightProbe(uint64 TargetSerial) const;

    /** Uses the shader Name for every pipeline made from it, from now on; on an error the old ones stay. An error too when no pipeline uses Name */
    TResult<void> ReloadShader(FStringView Name, TArrayView<const uint32> Spirv);

    /** The format of the image of scene light */
    static constexpr VkFormat LightFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

    /** The format of depth: 1 at the near plane, toward 0 far away. Shadow maps use it too, 1 nearest the sun */
    static constexpr VkFormat DepthFormat = VK_FORMAT_D32_SFLOAT;

private: // Types
    /** The most levels a depth pyramid has: enough for views 65536 pixels across */
    static constexpr uint32 MaxPyramidLevels = 16;

    /** What one view keeps from frame to frame */
    struct FViewState final
    {
        /** The exposure */
        TUniquePtr<struct FVulkanBuffer> Exposure;

        /** The scene's constants, one per frame in flight */
        TUniquePtr<struct FVulkanBuffer> Constants[2];

        /** The draws, each batch's draw, and the sections each draw shows, one set per frame in flight; the camera's draws first, then each cascade's */
        TUniquePtr<struct FVulkanBuffer> DrawCommands[2];
        TUniquePtr<struct FVulkanBuffer> BatchDraws[2];
        TUniquePtr<struct FVulkanBuffer> Visible[2];

        /** The views culling sees, one set per frame in flight */
        TUniquePtr<struct FVulkanBuffer> CullViews[2];

        /** The lines, points and billboards over the scene, and how many, one per frame in flight: those that test depth first */
        TUniquePtr<struct FVulkanBuffer> Shapes[2];
        int32 ShapeCount[2] = {};

        /** How many shapes test depth, one count per frame in flight */
        uint32 TestedShapes[2] = {};

        /** Where the probe writes, one per frame in flight */
        TUniquePtr<struct FVulkanBuffer> ProbeResults[2];

        /** The pixel each frame in flight asked for; unset for none */
        TOptional<FVector2> ProbePixels[2];

        /** The number each frame in flight's probe was asked for under */
        uint32 ProbeRequests[2] = {};

        /** The light last read back */
        TOptional<FLightProbe> Probe;

        /** Where culling counts the instances the camera sees and the triangles of every view, in GPU memory; none in Shipping */
        TUniquePtr<struct FVulkanBuffer> VisibleCounter;

        /** The count copied out for the CPU, one per frame in flight, and whether each frame counted */
        TUniquePtr<struct FVulkanBuffer> VisibleCounts[2];
        bool bCounted[2] = {};

        /** By primitive, whether the camera saw it: one read as last frame's answers while the other takes this frame's, swapped each frame */
        TUniquePtr<struct FVulkanBuffer> Seen[2];

        /** Which of Seen holds last frame's answers */
        int32 LastSeen = 0;

        /** True when Seen[LastSeen] holds the answers of this view's last frame for the instance scene SeenScene */
        bool bSeenValid = false;
        uint64 SeenScene = 0;

        /** The depth pyramid of occlusion culling, all levels one after another, and the view size it was made for */
        TUniquePtr<struct FVulkanBuffer> Pyramid;
        VkExtent2D PyramidSize{};

        /** The view the pyramid was drawn from: eye-relative world space to clip space, and the eye relative to the world's origin */
        FMatrix44 PyramidViewProjection;
        FVector PyramidEye;

        /** What occlusion culling's second pass reads, one per frame in flight */
        TUniquePtr<struct FVulkanBuffer> Occlusion[2];

        /** The map of the farthest cascade's still casters, one tile, kept over frames and copied into the shared map each frame */
        TUniquePtr<struct FVulkanImage> CachedMap;

        /** What its cached map was last drawn for */
        MInstanceScene::FKeptMap Kept;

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

    /** The images a view uses only while it is drawn, shared by every view of their size */
    struct FSceneImages final
    {
        /** Scene light and depth */
        TUniquePtr<struct FVulkanImage> Light;
        TUniquePtr<struct FVulkanImage> Depth;

        /** The bloom chain, each image half the size of the one before; made the first time a view blooms */
        TArray<TUniquePtr<struct FVulkanImage>> Bloom;

        /** The last frame a view used them */
        uint64 LastFrame = 0;
    };

    /** An instance scene's placed meshes in GPU memory, kept from frame to frame */
    struct FGpuScene final
    {
        /** Its primitives and sections, by record */
        TUniquePtr<struct FVulkanBuffer> Primitives;
        TUniquePtr<struct FVulkanBuffer> Sections;

        /** What is sent to them, one per frame in flight */
        TUniquePtr<struct FVulkanBuffer> Staging[2];

        /** The last frame it was sent what changed in, and the last it was drawn in */
        uint64 UploadFrame = ~0ull;
        uint64 LastFrame = 0;
    };

    /** What every shadow map a view draws in one frame shares: where it is recorded, the scene's GPU copy and draws, the eye and each cascade's side in texels */
    struct FShadowPass final
    {
        /** The commands it is recorded into, timed by Frames */
        VkCommandBuffer Commands = VK_NULL_HANDLE;
        class MVulkanFrames* Frames = nullptr;

        /** The view, and its frame slot */
        FViewState* State = nullptr;
        int32 Slot = 0;

        /** The scene's GPU copy and its batches in drawing order */
        const FGpuScene* Gpu = nullptr;
        TArrayView<const MInstanceScene::FBatch> Batches;

        /** The eye the scene is placed around */
        FVector Eye;

        /** Each cascade's side, in texels */
        int32 Resolution = 0;

        /** The frame it is recorded in */
        uint64 Frame = 0;
    };

    /** The vertices a graphics pipeline reads */
    enum class EVertexInput : uint8
    {
        /** None: the shader makes them */
        None,

        /** A mesh's whole vertex */
        Mesh,

        /** Only a mesh vertex's position */
        Position,
    };

    /** How a graphics pipeline writes its color */
    enum class EBlend : uint8
    {
        /** Replaces what is there */
        None,

        /** Premultiplied: adds the color over what is there, kept by one minus alpha */
        Over,

        /** Adds the color to what is there */
        Add,
    };

    /** How one of the scene's pipelines is made, and the pipeline itself */
    struct FPipeline final
    {
        /** The pipeline, made again when its shader is reloaded */
        VkPipeline Handle = VK_NULL_HANDLE;

        /** Its shader file's name, without extension */
        const char* Shader = "";

        /** The entry points of a graphics pipeline; no fragment entry for depth only */
        const char* Vertex = nullptr;
        const char* Fragment = nullptr;

        /** The entry point of a compute pipeline */
        const char* Compute = nullptr;

        /** The vertices a graphics pipeline reads */
        EVertexInput Input = EVertexInput::None;

        /** What a graphics pipeline draws into; undefined for none */
        VkFormat Color = VK_FORMAT_UNDEFINED;
        VkFormat Depth = VK_FORMAT_UNDEFINED;

        /** How a graphics pipeline writes its color */
        EBlend Blend = EBlend::None;

        /** True to draw the edges of the triangles instead of filling them */
        bool bWire = false;

        /** False to draw every triangle over the depth target without testing or writing depth */
        bool bDepthTest = true;

        /** Its name in GPU debuggers */
        const char* Label = "";
    };

private:
    /** Constructor */
    explicit MVulkanScene(class MVulkanDevice& InDevice);

    /** Makes Buffer hold at least Bytes, as a new buffer when it is too small */
    void Reserve(TUniquePtr<struct FVulkanBuffer>& Buffer, uint64 Bytes, VkBufferUsageFlags Usage, bool bMapped, FStringView Label);

    /** Sends Instances' changes since the last time to its GPU copy, once in frame Frame, and gives that copy; the whole of it when the copy is new or had to grow */
    FGpuScene& Upload(VkCommandBuffer Commands, MInstanceScene& Instances, uint64 Frame);

    /** Writes the draws of Instances into the draw buffers of the frame Slot, a set for each of ViewCount views, and each batch's draw; gives the batches in drawing order. With
     *  bSecondCamera the last view is the camera's second pass, whose runs split by state as the camera's do */
    TArray<MInstanceScene::FBatch> WriteDraws(MInstanceScene& Instances, FViewState& State, int32 Slot, int32 ViewCount, bool bSecondCamera);

    /** Culls the camera of Scene a second time, with Cull's buffers: everything in its view against the depth pyramid of the first pass's depth in Images, Size pixels large,
     *  into its second set of draws; writes what it saw for next frame. Frames times it */
    void RecordSecondCull(VkCommandBuffer Commands, class MVulkanFrames& Frames, FViewState& State, int32 Slot, const struct FDrawScene& Scene, FSceneImages& Images, VkExtent2D Size, const FGpuScene& Gpu, const struct FCullConstants& Cull, uint64 Frame);

    /** Builds State's depth pyramid from the depth image Depth, Size pixels large: each level the farthest depth of two by two of the one below */
    void RecordPyramid(VkCommandBuffer Commands, FViewState& State, struct FVulkanImage& Depth, VkExtent2D Size, uint64 Frame);

    /** The size of level Level of the depth pyramid of a view Size pixels large: one texel for each block of 2^(Level+1) pixels across and down */
    [[nodiscard]] static VkExtent2D GetPyramidLevelSize(VkExtent2D Size, uint32 Level);

    /** How many levels the depth pyramid of a view Size pixels large has, down to one texel, and where each starts, in floats; gives how many floats it holds */
    static uint32 GetPyramidLevels(VkExtent2D Size, uint32& OutLevelCount, uint32 (&OutStarts)[MaxPyramidLevels]);

    /** Where tile Tile of a shadow map cut into tiles TileSide texels across, two across and then down, begins */
    [[nodiscard]] static VkOffset2D GetTileOrigin(int32 Tile, int32 TileSide);

    /** Records Cascades into Map within Area, each into its tile from FirstTile on: their casters culled as views FirstView onward, timed as cascades FirstZone onward. Area is
     *  cleared first, unless bKeep draws over what it holds */
    void RecordShadows(const FShadowPass& Pass, TArrayView<const FShadowCascade> Cascades, int32 FirstZone, int32 FirstTile, int32 FirstView, struct FVulkanImage& Map, VkRect2D Area, bool bKeep);

    /** Copies the view's kept map of its still casters into the shared map's tile Tile, then draws over it Cascade's moving casters culled as view MovingView, unless that is IndexNone */
    void RecordKeptCascade(const FShadowPass& Pass, const FShadowCascade& Cascade, int32 Tile, int32 MovingView);

    /** Adds to OutShapes the lines of each slice of View that Cascades cull their casters by, swept toward the sun along TowardSun: the first SlicedCount cascades' */
    static void AddCascadeVolumes(const FSceneView& View, float Aspect, TArrayView<const FShadowCascade> Cascades, int32 SlicedCount, const FVector& TowardSun, TArray<struct FDrawShape>& OutShapes);

    /** Records the bloom chain of Images' light: down to the smallest image, then back up; Frames counts the draws */
    void RecordBloom(VkCommandBuffer Commands, class MVulkanFrames& Frames, FSceneImages& Images, uint64 Frame);

    /** Records one draw of Pipeline over the whole of Target, reading what Constants name, counted by Frames; with bLoad it keeps what Target holds */
    void DrawOver(VkCommandBuffer Commands, class MVulkanFrames& Frames, struct FVulkanImage& Target, int32 Pipeline, const void* Constants, uint32 ConstantBytes, bool bLoad);

    /** Binds Pipeline with the texture array, for drawing or for compute */
    void BindPipeline(VkCommandBuffer Commands, int32 Pipeline) const;

    /** Where the run of Batches that starts at Start ends: the batches after it in the same page and the same state, which one call draws. With bShadows only the cut-out bit
     *  of the state counts, since shadows draw every face */
    static int32 GetRunEnd(TArrayView<const MInstanceScene::FBatch> Batches, int32 Start, bool bShadows);

    /** Records the draws of Batches for one view with Pipeline, bound already unless it is ShadowPipeline, whose draws start at FirstCommand: one call per run of batches in the same page and state, issued up to the last draw culling gave an instance. ShadowPipeline reads the positions alone and draws every face, binding MaskedShadowPipeline and both vertex streams for a cut-out run; otherwise each run culls the faces its material hides, and in the lit scene's MeshPipeline a cut-out run binds MaskedMeshPipeline */
    void DrawBatches(VkCommandBuffer Commands, class MVulkanFrames& Frames, const FViewState& State, int32 Slot, TArrayView<const MInstanceScene::FBatch> Batches, int32 FirstCommand, int32 Pipeline) const;

    /** Writes Shapes where the frame Slot's drawing reads them */
    void UploadShapes(TArrayView<const struct FDrawShape> Shapes, FViewState& State, int32 Slot);

    /** Records Count of the view's shapes from First on, over the scene's part of the target, tested against Images' depth; Frames counts the draws */
    void DrawShapes(VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, const FViewState& State, const FSceneImages& Images, uint32 First, uint32 Count);

    /** Gives the bound pipeline the Bytes of Constants */
    void PushConstants(VkCommandBuffer Commands, const void* Constants, uint32 Bytes) const;

    /** The light from all around in View, in nits: the sky's above, and below the ground's, which sends back its albedo's share of the sun's and the sky's light */
    static void MakeAmbient(const struct FSceneView& View, float (&OutSky)[4], float (&OutGround)[4]);

    /** True when Scene's light is spread by bloom */
    [[nodiscard]] static bool HasBloom(const struct FDrawScene& Scene);

    /** The pipeline that draws the meshes in the view Mode */
    [[nodiscard]] static int32 GetMeshPipeline(ESceneViewMode Mode);

    /** How the tonemap shows the image in the view Mode: lit, false color, the colors as they are, or colors already in display space */
    [[nodiscard]] static uint32 GetTonemapMode(ESceneViewMode Mode);

    /** Creates the layout, describes every pipeline and makes them from the shaders built in */
    TResult<void> CreatePipelines();

    /** The pipeline that Pipeline describes, from the shader Spirv */
    [[nodiscard]] TResult<VkPipeline> CreatePipeline(const FPipeline& Pipeline, TArrayView<const uint32> Spirv);

    /** The state of the view Key drawn into the target TargetSerial, made the first time */
    FViewState& FindView(uint64 Key, uint64 TargetSerial);

    /** The images for views Size large, made the first time; Frame marks them used */
    FSceneImages& FindImages(VkExtent2D Size, uint64 Frame);

    /** Makes the shared shadow map hold four tiles of at least Resolution texels across */
    void ReserveShadowMap(int32 Resolution);

    /** Makes Images' bloom chain, once */
    void ReserveBloom(FSceneImages& Images);

    /** Releases everything State holds, once the GPU is done with it */
    void ReleaseView(FViewState& State);

    /** Releases everything Gpu holds, once the GPU is done with it */
    void ReleaseGpuScene(FGpuScene& Gpu);

    /** Releases everything Images holds, once the GPU is done with it */
    void ReleaseImages(FSceneImages& Images);

private: // Variables
    /** The pipelines, by their index below */
    static constexpr int32 MeshPipeline = 0;
    static constexpr int32 ShadowPipeline = 1;
    static constexpr int32 TonemapPipeline = 2;
    static constexpr int32 DownsamplePipeline = 3;
    static constexpr int32 UpsamplePipeline = 4;
    static constexpr int32 CullPipeline = 5;
    static constexpr int32 ExposurePipeline = 6;
    static constexpr int32 ProbePipeline = 7;
    static constexpr int32 ShapesPipeline = 8;
    static constexpr int32 MeshDebugPipeline = 9;
    static constexpr int32 MeshWirePipeline = 10;
    static constexpr int32 MeshComplexityPipeline = 11;
    static constexpr int32 MaskedMeshPipeline = 12;
    static constexpr int32 HzbPipeline = 13;
    static constexpr int32 MaskedShadowPipeline = 14;
    static constexpr int32 PipelineCount = 15;

    /** The device */
    class MVulkanDevice& Device;

    /** The layout every pipeline shares: the texture array, and push constants for every stage */
    VkPipelineLayout Layout = VK_NULL_HANDLE;

    /** Every pipeline and how it is made */
    FPipeline Pipelines[PipelineCount];

    /** Each view's state, by its key */
    TMap<uint64, FViewState> Views;

    /** The short-lived images, by their size: the width in the high half, the height in the low */
    TMap<uint64, FSceneImages> Images;

    /** The instance scenes' GPU copies, by the serial of their scene */
    TMap<uint64, FGpuScene> GpuScenes;

    /** The sun's shadow map that every view draws its cascades into: four tiles, two across and two down */
    TUniquePtr<struct FVulkanImage> ShadowMap;
};

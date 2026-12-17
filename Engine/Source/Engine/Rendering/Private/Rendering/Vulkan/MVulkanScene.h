#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/VulkanSceneTypes.h"

#include <volk.h>

// The GPU side of 3D scenes: the placed meshes kept in GPU memory and sent only where they
// changed, the sun's cascaded shadow maps, meshes lit in physical units into an image of scene
// light with depth, the exposure measured from it, the bloom spread from it, and the tonemapped
// result drawn into a target, with the outline a tool asks for around some meshes. Each view keeps
// its own exposure and buffers from frame to frame; views of one size share their short-lived
// images, and every view shares one shadow map
//
//     Scene.Record(Commands, Frames, DrawScene, ViewKey, TargetSerial, Frame);
//     // ... inside the target's rendering ...
//     Scene.Composite(Commands, Frames, DrawScene, ViewKey);
//     // ... the target's 2D drawing ...
//     Scene.DrawForeground(Commands, Frames, DrawScene, ViewKey);
class MVulkanScene final
{
public: // Functions
    /** The pipelines for Device, drawing the meshes InMeshes holds */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanScene>> Create(
        class MVulkanDevice& InDevice, const class MVulkanAssetStore& InMeshes);

    /** Waits for the GPU, then releases everything */
    ~MVulkanScene();

    MVulkanScene(const MVulkanScene&) = delete;
    MVulkanScene& operator=(const MVulkanScene&) = delete;

    /** Draws Scene's shadows and meshes, measures its exposure and spreads its bloom, for the view ViewKey drawn into
     *  the target TargetSerial, in frame Frame; Frames times each pass. Recorded outside any rendering */
    void Record(VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, uint64 ViewKey,
        uint64 TargetSerial, uint64 Frame);

    /** Draws the tonemapped scene of the view ViewKey over the target, its grid, its shapes that test depth, then the outline it
     *  asks for; Frames counts the draws. Recorded inside the target's rendering, after Record */
    void Composite(
        VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, uint64 ViewKey);

    /** Draws the shapes of the view ViewKey that show on top, over the target's 2D drawing; Frames counts the draws.
     *  Recorded inside the target's rendering, after its 2D drawing */
    void DrawForeground(
        VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, uint64 ViewKey);

    /** True when Scene has nothing to light, as it has no meshes and shows no sky: it then only clears its depth and draws
     *  its grid and shapes over the target's own background, and its exposure holds still */
    [[nodiscard]] static bool IsEmpty(const struct FDrawScene& Scene);

    /** Releases the state of views that were not drawn for a while, and the images no view used in the last frame */
    void ReleaseUnused(uint64 Frame);

    /** Reads what the GPU wrote in the frame slot Slot, which has finished: the light that probes asked for, and the
     *  culling counts */
    void ReadFinished(int32 Slot);

    /** The light last read back from a scene drawn into the target TargetSerial; unset before the first */
    [[nodiscard]] TOptional<FLightProbe> GetLightProbe(uint64 TargetSerial) const;

    /** Uses the shader Name for every pipeline made from it, from now on; on an error the old ones stay. An error too
     *  when no pipeline uses Name */
    TResult<void> ReloadShader(FStringView Name, TArrayView<const uint32> Spirv);

    /** The pipelines every pass draws with, the 2D sprites' too */
    [[nodiscard]] const class MVulkanScenePipelines& GetPipelines() const { return *Pipelines; }

private:
    /** Constructor */
    MVulkanScene(class MVulkanDevice& InDevice, const class MVulkanAssetStore& InMeshes,
        TUniquePtr<class MVulkanScenePipelines> InPipelines);

    /** What the passes of the view ViewKey drawing Scene share, when the view and the images of its size exist; nothing
     *  is made */
    [[nodiscard]] TOptional<FVulkanScenePass> FindPass(
        VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, uint64 ViewKey);

    /** What the passes of the view State drawing Scene with the images Set share, in the view's last frame */
    [[nodiscard]] FVulkanScenePass MakePass(VkCommandBuffer Commands, class MVulkanFrames& Frames,
        const struct FDrawScene& Scene, FVulkanViewState& State, FVulkanSceneImages& Set);

    /** Clears the depth of a view with nothing to light, for its grid and shapes; nothing when it has neither */
    static void RecordEmpty(FVulkanScenePass& Pass);

    /** Records the passes of a scene with meshes: shadows, culling, meshes, exposure and bloom */
    void RecordLit(FVulkanScenePass& Pass, class MInstanceScene& Instances);

    /** Writes the view's shapes and, when the cascade volumes are shown, the slices Shadows culled their casters by */
    static void UploadShapes(FVulkanScenePass& Pass, const FVulkanShadowFrame& Shadows);

    /** The GPU copy of Instances, made the first time, with its changes sent once in frame Frame */
    FVulkanGpuScene& FindGpuScene(VkCommandBuffer Commands, class MInstanceScene& Instances, uint64 Frame);

    /** Sends Instances' changes since the last time to its GPU copy Gpu, in frame Frame; the whole of it when the copy
     *  is new or had to grow */
    void UploadGpuScene(VkCommandBuffer Commands, class MInstanceScene& Instances, FVulkanGpuScene& Gpu, uint64 Frame);

    /** Writes into Staging from Start the records of Records listed in Changed, in order, or all of them when bWhole,
     *  and gives the copies that move each run of neighbors to its place */
    template <typename Type>
    [[nodiscard]] static TArray<VkBufferCopy> Stage(TArrayView<const Type> Records, TArrayView<const int32> Changed,
        bool bWhole, struct FVulkanBuffer& Staging, uint64 Start);

    /** Indices, smallest first */
    [[nodiscard]] static TArray<int32> GetSorted(TArrayView<const int32> Indices);

    /** The state of the view Key drawn into the target TargetSerial, made the first time */
    FVulkanViewState& FindView(uint64 Key, uint64 TargetSerial);

    /** The images for views Size large, made the first time; Frame marks them used */
    FVulkanSceneImages& FindImages(VkExtent2D Size, uint64 Frame);

    /** Releases, once the GPU is done with them, the GPU resources of every entry of Held last used more than
     *  KeptFrames frames before frame Frame, and removes those entries */
    template <typename Type>
    void ReleaseUnused(TMap<uint64, Type>& Held, uint64 KeptFrames, uint64 Frame);

    /** Releases every buffer and image Held keeps, found by reflection, once the GPU is done with them */
    template <typename Type>
    void ReleaseMembers(Type& Held);

    /** Releases Member when it is a buffer or an image, a list of them, or a frame slot; anything else stays */
    template <typename Type>
    void Release(Type& Member);

    /** The resource Result made; a failure stops the program */
    template <typename Type>
    [[nodiscard]] static TUniquePtr<Type> Made(TResult<TUniquePtr<Type>> Result);

    /** The size of Scene's view in pixels, at least one each way */
    [[nodiscard]] static VkExtent2D GetSize(const struct FDrawScene& Scene);

    /** The key of the images for views Size large: the width in the high half, the height in the low */
    [[nodiscard]] static uint64 GetImagesKey(VkExtent2D Size)
    {
        return (static_cast<uint64>(Size.width) << 32) | Size.height;
    }

private: // Variables
    /** The device */
    class MVulkanDevice& Device;

    /** The meshes and materials the passes draw */
    const class MVulkanAssetStore& Meshes;

    /** The pipelines every pass draws with */
    TUniquePtr<class MVulkanScenePipelines> Pipelines;

    /** Each view's state, by its key */
    TMap<uint64, FVulkanViewState> Views;

    /** The short-lived images, by their size's key */
    TMap<uint64, FVulkanSceneImages> Images;

    /** The instance scenes' GPU copies, by the serial of their scene */
    TMap<uint64, FVulkanGpuScene> GpuScenes;

    /** The stars and the Milky Way that every view draws */
    FVulkanNightSky NightSky;

    /** The noise that every view's clouds are made of */
    FVulkanCloudNoise CloudNoise;

    /** The sun's shadow map that every view draws its cascades into: four tiles, two across and two down */
    TUniquePtr<struct FVulkanImage> ShadowMap;
};

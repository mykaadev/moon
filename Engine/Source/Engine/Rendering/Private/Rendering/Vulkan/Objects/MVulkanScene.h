#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Rendering/Vulkan/Types/VulkanSceneTypes.h"

#include <volk.h>

// The GPU side of 3D scenes: meshes, shadows, lighting, exposure, bloom, tonemap and outline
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

    /** Draws Scene's shadows and meshes, measures exposure and spreads bloom */
    void Record(VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, uint64 ViewKey,
        uint64 TargetSerial, uint64 Frame);

    /** Draws the tonemapped scene, grid, depth-tested shapes and outline over the target */
    void Composite(
        VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, uint64 ViewKey);

    /** Draws the view's shapes that show on top, over the target's 2D drawing */
    void DrawForeground(
        VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, uint64 ViewKey);

    /** True when Scene has no meshes and no sky */
    [[nodiscard]] static bool IsEmpty(const struct FDrawScene& Scene);

    /** Releases the state of views not drawn for a while, and unused images */
    void ReleaseUnused(uint64 Frame);

    /** Reads what the GPU wrote in the finished frame slot: probe light and culling counts */
    void ReadFinished(int32 Slot);

    /** The light last read back from a scene drawn into the target TargetSerial */
    [[nodiscard]] TOptional<FLightProbe> GetLightProbe(uint64 TargetSerial) const;

    /** Starts to make every pipeline of the shader Name again, from Spirv, beside the frames */
    void ReloadShader(FStringView Name, TArray<uint32> Spirv);

    /** Uses the pipelines that ReloadShader started and that are ready now, and draws again what older ones left */
    void UseReloaded();

    /** The pipelines every pass draws with, made once the first scene draws */
    [[nodiscard]] const class MVulkanScenePipelines& GetPipelines() const { return *Pipelines; }

private:
    /** Constructor */
    MVulkanScene(class MVulkanDevice& InDevice, const class MVulkanAssetStore& InMeshes,
        TUniquePtr<class MVulkanScenePipelines> InPipelines);

    /** Makes the pipelines the first time; false when this GPU cannot draw 3D, which is told once */
    [[nodiscard]] bool MakePipelines();

    /** What the passes of one view share, when the view and its size's images exist */
    [[nodiscard]] TOptional<FVulkanScenePass> FindPass(
        VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, uint64 ViewKey);

    /** What the passes of the view State share, in the view's last frame */
    [[nodiscard]] FVulkanScenePass MakePass(VkCommandBuffer Commands, class MVulkanFrames& Frames,
        const struct FDrawScene& Scene, FVulkanViewState& State, FVulkanSceneImages& Set);

    /** Clears the depth of a view with nothing to light, for its grid and shapes */
    static void RecordEmpty(FVulkanScenePass& Pass);

    /** Records the passes of a scene with meshes: shadows, culling, meshes, exposure and bloom */
    void RecordLit(FVulkanScenePass& Pass, class MInstanceScene& Instances);

    /** The GPU copy of Instances, made the first time, with its changes sent and its poses worked out once in frame Frame, whose first view shows Scene */
    FVulkanGpuScene& FindGpuScene(
        VkCommandBuffer Commands, class MVulkanFrames& Frames, class MInstanceScene& Instances, const struct FDrawScene& Scene, uint64 Frame);

    /** Sends Instances' changes to its GPU copy in frame Frame; all of it when the copy is new */
    void UploadGpuScene(VkCommandBuffer Commands, class MInstanceScene& Instances, FVulkanGpuScene& Gpu, uint64 Frame);

    /** Keeps the primitives that Copies replaces as they are now, so shaders know where each was last frame */
    static void CopyLastPrimitives(VkCommandBuffer Commands, FVulkanGpuScene& Gpu, const FVulkanBuffer& Staging,
        TArrayView<const VkBufferCopy> Copies, bool bWhole, uint64 Frame);

    /** Writes the changed records into Staging; gives the copies moving each run to its place */
    template <typename Type>
    [[nodiscard]] static TArray<VkBufferCopy> Stage(TArrayView<const Type> Records, TArrayView<const int32> Changed,
        bool bWhole, struct FVulkanBuffer& Staging, uint64 Start);

    /** Indices, smallest first */
    [[nodiscard]] static TArray<int32> GetSorted(TArrayView<const int32> Indices);

    /** The state of the view Key drawn into the target TargetSerial, made the first time by Commands; Frame marks it
     * used */
    FVulkanViewState& FindView(VkCommandBuffer Commands, uint64 Key, uint64 TargetSerial, uint64 Frame);

    /** The images for views Size large, made the first time; Frame marks them used */
    FVulkanSceneImages& FindImages(VkExtent2D Size, uint64 Frame);

    /** Releases the GPU resources of Held entries unused for over KeptFrames, and removes them */
    template <typename Type>
    void ReleaseUnused(TMap<uint64, Type>& Held, uint64 KeptFrames, uint64 Frame);

    /** Releases every buffer and image Held keeps, found by reflection, once the GPU is done with them */
    template <typename Type>
    void ReleaseMembers(Type& Held);

    /** Releases Member when it is a buffer, an image, a list of them, or a struct that holds some */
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

    /** True once it was told that 3D cannot be drawn here */
    bool bRefused = false;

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
};

#pragma once

#include "CoreMinimal.h"

#include <volk.h>

// The GPU side of 3D scenes: meshes lit in physical units into an image of scene light with
// depth, the exposure measured from it, and the tonemapped result drawn into a target. Each
// target that shows a scene keeps its own images and exposure
class MVulkanScene final
{
public: // Functions
    /** The pipelines for Device */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanScene>> Create(class MVulkanDevice& InDevice);

    /** Waits for the GPU, then releases everything */
    ~MVulkanScene();

    MVulkanScene(const MVulkanScene&) = delete;
    MVulkanScene& operator=(const MVulkanScene&) = delete;

    /** Draws Scene's meshes and measures its exposure, for the target Key, in frame Frame. Recorded outside any rendering */
    void Record(VkCommandBuffer Commands, const struct FDrawScene& Scene, const void* Key, uint64 Frame);

    /** Draws the tonemapped scene over the target. Recorded inside the target's rendering, after Record */
    void Composite(VkCommandBuffer Commands, const struct FDrawScene& Scene, const void* Key);

    /** Releases the images of targets that showed no scene for a while */
    void ReleaseUnused(uint64 Frame);

    /** Uses the shader Name, if it is one of the scene's, from now on; on an error the old one stays. False when Name is not the scene's */
    bool ReloadShader(FStringView Name, TArrayView<const uint32> Spirv, TResult<void>& OutResult);

    /** The format of the image of scene light */
    static constexpr VkFormat LightFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

    /** The format of depth: 1 at the near plane, toward 0 far away */
    static constexpr VkFormat DepthFormat = VK_FORMAT_D32_SFLOAT;

private: // Types
    /** What one target that shows a scene keeps */
    struct FViewTargets final
    {
        /** Scene light and depth */
        TUniquePtr<struct FVulkanImage> Light;
        TUniquePtr<struct FVulkanImage> Depth;

        /** The exposure, kept from frame to frame */
        TUniquePtr<struct FVulkanBuffer> Exposure;

        /** The scene's constants, one per frame in flight */
        TUniquePtr<struct FVulkanBuffer> Constants[2];

        /** The placed meshes, their draws, and the instances each draw shows, one set per frame in flight */
        TUniquePtr<struct FVulkanBuffer> Instances[2];
        TUniquePtr<struct FVulkanBuffer> DrawCommands[2];
        TUniquePtr<struct FVulkanBuffer> Visible[2];

        /** The last frame it was drawn in */
        uint64 LastFrame = 0;
    };

    /** One draw: every placed instance of one run of one mesh */
    struct FBatch final
    {
        /** The mesh's buffers */
        const struct FVulkanBuffer* Vertices = nullptr;
        const struct FVulkanBuffer* Indices = nullptr;

        /** Where the run starts in the index buffer */
        uint32 FirstIndex = 0;
    };

private:
    /** Constructor */
    explicit MVulkanScene(class MVulkanDevice& InDevice);

    /** Makes Buffer hold at least Bytes, as a new buffer when it is too small */
    void Reserve(TUniquePtr<struct FVulkanBuffer>& Buffer, uint64 Bytes, VkBufferUsageFlags Usage, bool bMapped, FStringView Label);

    /** Writes Scene's meshes into the instance and draw buffers of the frame Slot, grouped into draws; gives the draws */
    TArray<FBatch> WriteInstances(const struct FDrawScene& Scene, FViewTargets& Targets, int32 Slot);

    /** The culling pipeline from Spirv */
    [[nodiscard]] TResult<VkPipeline> CreateCullPipeline(TArrayView<const uint32> Spirv);

    /** Creates the layouts and pipelines */
    TResult<void> CreatePipelines();

    /** The mesh pipeline from Spirv */
    [[nodiscard]] TResult<VkPipeline> CreateMeshPipeline(TArrayView<const uint32> Spirv);

    /** The tonemap pipeline from Spirv */
    [[nodiscard]] TResult<VkPipeline> CreateTonemapPipeline(TArrayView<const uint32> Spirv);

    /** The exposure pipeline from Spirv */
    [[nodiscard]] TResult<VkPipeline> CreateExposurePipeline(TArrayView<const uint32> Spirv);

    /** The shader module of Spirv; null on an error */
    [[nodiscard]] VkShaderModule CreateModule(TArrayView<const uint32> Spirv) const;

    /** The targets of Key, made or resized for Size */
    FViewTargets& FindTargets(const void* Key, VkExtent2D Size);

private: // Variables
    /** The device */
    class MVulkanDevice& Device;

    /** The layout of the mesh and tonemap pipelines, and of the exposure pipeline */
    VkPipelineLayout GraphicsLayout = VK_NULL_HANDLE;
    VkPipelineLayout ComputeLayout = VK_NULL_HANDLE;

    /** The pipelines */
    VkPipeline MeshPipeline = VK_NULL_HANDLE;
    VkPipeline TonemapPipeline = VK_NULL_HANDLE;
    VkPipeline ExposurePipeline = VK_NULL_HANDLE;
    VkPipeline CullPipeline = VK_NULL_HANDLE;

    /** The layout of the culling pipeline */
    VkPipelineLayout CullLayout = VK_NULL_HANDLE;

    /** Each target's images, by its key */
    TMap<uint64, FViewTargets> Views;
};

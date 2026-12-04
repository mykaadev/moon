#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"

#include <volk.h>

// The GPU side of 3D scenes: the sun's cascaded shadow maps, meshes lit in physical units into
// an image of scene light with depth, the exposure measured from it, the bloom spread from it,
// and the tonemapped result drawn into a target. Each target that shows a scene keeps its own
// images and exposure
class MVulkanScene final
{
public: // Functions
    /** The pipelines for Device */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanScene>> Create(class MVulkanDevice& InDevice);

    /** Waits for the GPU, then releases everything */
    ~MVulkanScene();

    MVulkanScene(const MVulkanScene&) = delete;
    MVulkanScene& operator=(const MVulkanScene&) = delete;

    /** Draws Scene's shadows and meshes, measures its exposure and spreads its bloom, for the target Key, in frame Frame; Frames times each pass. Recorded outside any rendering */
    void Record(VkCommandBuffer Commands, class MVulkanFrames& Frames, const struct FDrawScene& Scene, const void* Key, uint64 Frame);

    /** Draws the tonemapped scene over the target. Recorded inside the target's rendering, after Record */
    void Composite(VkCommandBuffer Commands, const struct FDrawScene& Scene, const void* Key);

    /** Releases the images of targets that showed no scene for a while */
    void ReleaseUnused(uint64 Frame);

    /** Reads what the GPU wrote in the frame slot Slot, which has finished: the light that probes asked for */
    void ReadFinished(int32 Slot);

    /** The light last read back from the scene of the target Key; unset before the first */
    [[nodiscard]] TOptional<FLightProbe> GetLightProbe(const void* Key) const;

    /** Uses the shader Name, if it is one of the scene's, from now on; on an error the old one stays. False when Name is not the scene's */
    bool ReloadShader(FStringView Name, TArrayView<const uint32> Spirv, TResult<void>& OutResult);

    /** The format of the image of scene light */
    static constexpr VkFormat LightFormat = VK_FORMAT_R16G16B16A16_SFLOAT;

    /** The format of depth: 1 at the near plane, toward 0 far away. Shadow maps use it too, 1 nearest the sun */
    static constexpr VkFormat DepthFormat = VK_FORMAT_D32_SFLOAT;

private: // Types
    /** What one target that shows a scene keeps */
    struct FViewTargets final
    {
        /** Scene light and depth */
        TUniquePtr<struct FVulkanImage> Light;
        TUniquePtr<struct FVulkanImage> Depth;

        /** The sun's shadow map: every cascade's tile in one image */
        TUniquePtr<struct FVulkanImage> ShadowMap;

        /** The bloom chain, each image half the size of the one before */
        TArray<TUniquePtr<struct FVulkanImage>> Bloom;

        /** The exposure, kept from frame to frame */
        TUniquePtr<struct FVulkanBuffer> Exposure;

        /** The scene's constants, one per frame in flight */
        TUniquePtr<struct FVulkanBuffer> Constants[2];

        /** The placed meshes, their draws, and the instances each draw shows, one set per frame in flight; the camera's draws first, then each cascade's */
        TUniquePtr<struct FVulkanBuffer> Instances[2];
        TUniquePtr<struct FVulkanBuffer> DrawCommands[2];
        TUniquePtr<struct FVulkanBuffer> Visible[2];

        /** The views culling sees, one set per frame in flight */
        TUniquePtr<struct FVulkanBuffer> CullViews[2];

        /** Where the probe writes, one per frame in flight, and the pixel each frame asked for */
        TUniquePtr<struct FVulkanBuffer> ProbeResults[2];
        TOptional<FVector2> ProbePixels[2];

        /** The light last read back */
        TOptional<FLightProbe> Probe;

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

private:
    /** Constructor */
    explicit MVulkanScene(class MVulkanDevice& InDevice);

    /** Makes Buffer hold at least Bytes, as a new buffer when it is too small */
    void Reserve(TUniquePtr<struct FVulkanBuffer>& Buffer, uint64 Bytes, VkBufferUsageFlags Usage, bool bMapped, FStringView Label);

    /** Writes Scene's meshes into the instance and draw buffers of the frame Slot, grouped into draws, with a set of draws for each of ViewCount views; gives the draws */
    TArray<FBatch> WriteInstances(const struct FDrawScene& Scene, FViewTargets& Targets, int32 Slot, int32 ViewCount);

    /** Records the shadow map of Cascades: each cascade's casters among Batches into its tile */
    void RecordShadows(VkCommandBuffer Commands, class MVulkanFrames& Frames, FViewTargets& Targets, int32 Slot, TArrayView<const FBatch> Batches, TArrayView<const struct FShadowCascade> Cascades, int32 Resolution);

    /** Records the bloom chain of Targets' light: down to the smallest image, then back up */
    void RecordBloom(VkCommandBuffer Commands, FViewTargets& Targets);

    /** Records one draw of Pipeline over the whole of Target, reading what Constants name; with bLoad it keeps what Target holds */
    void DrawOver(VkCommandBuffer Commands, struct FVulkanImage& Target, VkPipeline Pipeline, const void* Constants, uint32 ConstantBytes, bool bLoad);

    /** True when Scene's light is spread by bloom */
    [[nodiscard]] static bool HasBloom(const struct FDrawScene& Scene);

    /** Creates the layouts and pipelines */
    TResult<void> CreatePipelines();

    /** A graphics pipeline running VertexMain and Fragment, when not null, of Spirv: it reads Input, writes Color and Depth when they are not undefined, and blends as Blend says. Label names it in GPU debuggers */
    [[nodiscard]] TResult<VkPipeline> CreateGraphicsPipeline(TArrayView<const uint32> Spirv, const char* Fragment, EVertexInput Input, VkFormat Color, VkFormat Depth, EBlend Blend, FStringView Label);

    /** A compute pipeline running Entry of Spirv, named Label */
    [[nodiscard]] TResult<VkPipeline> CreateComputePipeline(TArrayView<const uint32> Spirv, const char* Entry, FStringView Label);

    /** The shader module of Spirv; null on an error */
    [[nodiscard]] VkShaderModule CreateModule(TArrayView<const uint32> Spirv) const;

    /** The targets of Key, made or resized for Size */
    FViewTargets& FindTargets(const void* Key, VkExtent2D Size);

    /** Makes Targets' shadow map Width by Height texels */
    void ReserveShadowMap(FViewTargets& Targets, uint32 Width, uint32 Height);

    /** Makes Targets' bloom chain fit its light image */
    void ReserveBloom(FViewTargets& Targets);

    /** Releases everything Targets holds, once the GPU is done with it */
    void ReleaseTargets(FViewTargets& Targets);

private: // Variables
    /** The device */
    class MVulkanDevice& Device;

    /** The layout of the graphics pipelines, and of the compute pipelines */
    VkPipelineLayout GraphicsLayout = VK_NULL_HANDLE;
    VkPipelineLayout ComputeLayout = VK_NULL_HANDLE;

    /** The pipelines */
    VkPipeline MeshPipeline = VK_NULL_HANDLE;
    VkPipeline ShadowPipeline = VK_NULL_HANDLE;
    VkPipeline TonemapPipeline = VK_NULL_HANDLE;
    VkPipeline ExposurePipeline = VK_NULL_HANDLE;
    VkPipeline CullPipeline = VK_NULL_HANDLE;
    VkPipeline ProbePipeline = VK_NULL_HANDLE;
    VkPipeline DownsamplePipeline = VK_NULL_HANDLE;
    VkPipeline UpsamplePipeline = VK_NULL_HANDLE;

    /** Each target's images, by its key */
    TMap<uint64, FViewTargets> Views;
};

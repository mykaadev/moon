#pragma once

#include "CoreMinimal.h"

#include <volk.h>

/** Frames the CPU may record ahead of the GPU; what a frame writes is kept once per frame in flight */
inline constexpr int32 FramesInFlight = 2;

// The GPU side of each frame: the frame's image, the passes drawn into it and into render
// targets, the UI over it, and the copy to the window. Two frames are in flight: the CPU
// records one while the GPU draws the other
class MVulkanFrames final
{
public: // Functions
    /** The frames for Device; with a swapchain, frames are shown in the window */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanFrames>> Create(
        class MVulkanDevice& InDevice, class MVulkanSwapchain* InSwapchain);

    /** Waits for the GPU, then releases everything */
    ~MVulkanFrames();

    MVulkanFrames(const MVulkanFrames&) = delete;
    MVulkanFrames& operator=(const MVulkanFrames&) = delete;

    /** The format of every image drawn into */
    static constexpr VkFormat ColorFormat = VK_FORMAT_R8G8B8A8_UNORM;

    /** Starts a frame Size pixels large: waits until its slot is free and records the GPU times of the frame that used
     *  it */
    void BeginFrame(VkExtent2D Size);

    /** The frame's size in pixels; unset before the first frame */
    [[nodiscard]] TOptional<VkExtent2D> GetFrameSize() const;

    /** Records List, then the UI over it, and sends them to the GPU. With bReadBack, the frame is also copied where
     *  ReadBack finds it */
    void Submit(const struct FDrawList& List, struct ImDrawData* UI, bool bReadBack);

    /** Waits for the submitted frame and gives its pixels */
    [[nodiscard]] TResult<struct FImage> ReadBack();

    /** Shows the submitted frame in the window, if there is one */
    void Present();

    /** Uses the shader Name from now on; on an error the old one stays */
    TResult<void> ReloadShader(FStringView Name, TArrayView<const uint32> Spirv);

    /** Starts a named region of Commands that the GPU times for Insights and that GPU debuggers show. Name must be a
     *  string literal */
    void BeginZone(VkCommandBuffer Commands, const char* Name);

    /** Ends the last region that BeginZone started */
    void EndZone(VkCommandBuffer Commands);

    /** Counts Count draw calls recorded into the frame */
    void CountDraws(int32 Count) { Counts.GpuDraws += Count; }

    /** Counts Count shadow cascades drawn in the frame */
    void CountCascades(int32 Count) { Counts.CascadesDrawn += Count; }

    /** Counts Count draw calls of cut-out shadow casters recorded into the frame */
    void CountMaskedShadowDraws(int32 Count) { Counts.MaskedShadowDraws += Count; }

    /** Counts Count regions of cached shadow maps drawn in the frame */
    void CountShadowRegions(int32 Count) { Counts.ShadowRegionsDrawn += Count; }

    /** Counts Count moving shadow casters drawn over cached shadow maps in the frame */
    void CountMovingCasters(int32 Count) { Counts.ShadowMovingCasters += Count; }

    /** The light last read back from the scene drawn into Target, or into the frame when Target is null */
    [[nodiscard]] TOptional<struct FLightProbe> GetLightProbe(const struct FVulkanImage* Target) const;

    /** Starts drawing the UI with Vulkan */
    TResult<void> StartUI();

    /** Stops drawing the UI with Vulkan */
    void StopUI();

private: // Types
    /** A region of a frame's commands that the GPU timed */
    struct FZone
    {
        /** Its name in Insights, a string literal */
        const char* Name = nullptr;

        /** Its timestamps */
        uint32 StartQuery = 0;
        uint32 EndQuery = 0;

        /** How many regions it lies in */
        int32 Depth = 0;
    };

    /** What one frame in flight owns */
    struct FFrameSlot
    {
        /** Its commands */
        VkCommandPool Pool = VK_NULL_HANDLE;
        VkCommandBuffer Commands = VK_NULL_HANDLE;

        /** Signaled when the GPU has finished it */
        VkFence Done = VK_NULL_HANDLE;

        /** Signaled when the window's image can be written */
        VkSemaphore ImageReady = VK_NULL_HANDLE;

        /** Its timestamps */
        VkQueryPool Queries = VK_NULL_HANDLE;

        /** Its timed regions, in the order they started */
        TArray<FZone> Zones;

        /** The regions that are open, innermost last, by their place in Zones; -1 for one that is not timed */
        TArray<int32> OpenZones;

        /** The next timestamp to write */
        uint32 NextQuery = 0;

        /** True when its timestamps were written */
        bool bTimed = false;

        /** The trace frame it was recorded in */
        uint64 TraceFrame = 0;

        /** The trace clock when it was submitted */
        uint64 SubmitNanoseconds = 0;

        /** The frame number it was recorded in */
        uint64 FrameNumber = 0;

        /** Vertices and indices, written by the CPU and read by the GPU */
        TUniquePtr<struct FVulkanBuffer> Vertices;
        TUniquePtr<struct FVulkanBuffer> Indices;
    };

    /** What the sprite shader gets with each batch: pixels to clip space */
    struct FSpriteConstants
    {
        /** Multiplies a position */
        FVector2 Scale;

        /** Then is added */
        FVector2 Offset;
    };

    /** What the frame drew, counted for Insights */
    struct FFrameCounts
    {
        /** Draw calls */
        int32 GpuDraws = 0;

        /** Shadow cascades */
        int32 CascadesDrawn = 0;

        /** Draw calls of cut-out shadow casters, which read their base color */
        int32 MaskedShadowDraws = 0;

        /** Regions of cached shadow maps */
        int32 ShadowRegionsDrawn = 0;

        /** Moving shadow casters drawn over cached shadow maps */
        int32 ShadowMovingCasters = 0;
    };

    /** The most timestamps a frame takes: two per timed region */
    static constexpr uint32 MaxQueries = 512;

private:
    /** Constructor */
    MVulkanFrames(class MVulkanDevice& InDevice, class MVulkanSwapchain* InSwapchain);

    /** Creates the slots and the sprite pipeline */
    TResult<void> CreateObjects();

    /** Creates the layout of the pipeline that draws every pass */
    TResult<void> CreatePipelineLayout();

    /** Creates the pipeline that draws every pass, with the shader Spirv; with bLayers, the one that adds each layer's
     *  color instead */
    [[nodiscard]] TResult<VkPipeline> CreatePipeline(TArrayView<const uint32> Spirv, bool bLayers);

    /** Creates both sprite pipelines from the shader Spirv, in place of the ones there were */
    TResult<void> CreatePipelines(TArrayView<const uint32> Spirv);

    /** Copies List's vertices and indices into Slot's buffers, which grow to hold them */
    void UploadDrawList(FFrameSlot& Slot, const struct FDrawList& List);

    /** Records the UI over the frame */
    void RecordUI(VkCommandBuffer Commands, struct ImDrawData* UI);

    /** Records the copy of the frame into the window's next image, when one is free */
    void RecordCopyToWindow(VkCommandBuffer Commands, FFrameSlot& Slot);

    /** Records the copy of the frame where ReadBack finds it */
    void RecordReadBack(VkCommandBuffer Commands);

    /** Sends Slot's commands to the GPU, waiting for the window's image when one was taken */
    void SubmitCommands(FFrameSlot& Slot);

    /** Records the passes of List */
    void RecordPasses(VkCommandBuffer Commands, FFrameSlot& Slot, const struct FDrawList& List);

    /** Records Pass into Target: its scene's image, its sprite batches, then its scene's shapes on top. ViewKey names
     *  its scene's view */
    void RecordPass(VkCommandBuffer Commands, FFrameSlot& Slot, const struct FDrawPass& Pass,
        struct FVulkanImage& Target, uint64 ViewKey);

    /** Records Pass's sprite batches into Target */
    void RecordBatches(
        VkCommandBuffer Commands, FFrameSlot& Slot, const struct FDrawPass& Pass, const struct FVulkanImage& Target);

    /** Adds the GPU times of Slot to the trace */
    void TraceTimes(const FFrameSlot& Slot);

private: // Variables
    /** The device */
    class MVulkanDevice& Device;

    /** The window's images, or null when nothing is shown */
    class MVulkanSwapchain* Swapchain = nullptr;

    /** The frames in flight */
    FFrameSlot Slots[FramesInFlight];

    /** The slot of the current frame */
    int32 Current = 0;

    /** Frames started so far */
    uint64 FrameNumber = 0;

    /** The frame's image, as large as the window */
    TUniquePtr<struct FVulkanImage> FrameImage;

    /** The window image taken for the submitted frame, or unset */
    TOptional<uint32> AcquiredImage;

    /** Where ReadBack finds the frame's pixels */
    TUniquePtr<struct FVulkanBuffer> ReadBackBuffer;

    /** Draws 3D scenes */
    TUniquePtr<class MVulkanScene> Scene;

    /** The sprite pipeline */
    VkPipelineLayout PipelineLayout = VK_NULL_HANDLE;
    VkPipeline Pipeline = VK_NULL_HANDLE;

    /** The sprite pipeline that adds each layer's color, for the view of how many layers each pixel drew */
    VkPipeline LayersPipeline = VK_NULL_HANDLE;

    /** True while the UI draws with Vulkan */
    bool bUIStarted = false;

    /** True once a frame had more timed regions than the query pool holds */
    bool bQueriesFull = false;

    /** What the frame drew so far */
    FFrameCounts Counts;
};

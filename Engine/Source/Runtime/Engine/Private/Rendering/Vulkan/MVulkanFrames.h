#pragma once

#include "CoreMinimal.h"

#include <volk.h>
#include <vk_mem_alloc.h>

// The GPU side of each frame: the frame's image, the passes drawn into it and into render
// targets, the UI over it, and the copy to the window. Two frames are in flight: the CPU
// records one while the GPU draws the other
class MVulkanFrames final
{
public: // Functions
    /** The frames for Device; with a swapchain, frames are shown in the window */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanFrames>> Create(class MVulkanDevice& InDevice, class MVulkanSwapchain* InSwapchain);

    /** Waits for the GPU, then releases everything */
    ~MVulkanFrames();

    MVulkanFrames(const MVulkanFrames&) = delete;
    MVulkanFrames& operator=(const MVulkanFrames&) = delete;

    /** The format of every image drawn into */
    static constexpr VkFormat ColorFormat = VK_FORMAT_R8G8B8A8_UNORM;

    /** Starts a frame Size pixels large: waits until its slot is free and records the GPU times of the frame that used it */
    void BeginFrame(VkExtent2D Size);

    /** The frame's size in pixels; unset before the first frame */
    [[nodiscard]] TOptional<VkExtent2D> GetFrameSize() const;

    /** Records List, then the UI over it, and sends them to the GPU. With bReadBack, the frame is also copied where ReadBack finds it */
    void Submit(const struct FDrawList& List, struct ImDrawData* UI, bool bReadBack);

    /** Waits for the submitted frame and gives its pixels */
    [[nodiscard]] TResult<struct FImage> ReadBack();

    /** Shows the submitted frame in the window, if there is one */
    void Present();

    /** Uses the shader Name from now on; on an error the old one stays */
    TResult<void> ReloadShader(FStringView Name, TArrayView<const uint32> Spirv);

    /** Starts drawing the UI with Vulkan */
    TResult<void> StartUI();

    /** Stops drawing the UI with Vulkan */
    void StopUI();

private: // Types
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

        /** True when its timestamps were written */
        bool bTimed = false;

        /** The trace frame it was recorded in */
        uint64 TraceFrame = 0;

        /** The trace clock when it was submitted */
        uint64 SubmitNanoseconds = 0;

        /** The frame number it was recorded in */
        uint64 FrameNumber = 0;

        /** Vertices and indices, written by the CPU and read by the GPU */
        VkBuffer Vertices = VK_NULL_HANDLE;
        VmaAllocation VertexMemory = nullptr;
        void* VertexData = nullptr;
        VkDeviceSize VertexCapacity = 0;
        VkBuffer Indices = VK_NULL_HANDLE;
        VmaAllocation IndexMemory = nullptr;
        void* IndexData = nullptr;
        VkDeviceSize IndexCapacity = 0;
    };

    /** What the sprite shader gets with each batch: pixels to clip space */
    struct FSpriteConstants
    {
        /** Multiplies a position */
        FVector2 Scale;

        /** Then is added */
        FVector2 Offset;
    };

    /** The timestamps taken in each frame */
    enum class ETimestamp : uint32
    {
        Start,
        Drawn,
        UI,
        Copied,
        Count
    };

private:
    /** Constructor */
    MVulkanFrames(class MVulkanDevice& InDevice, class MVulkanSwapchain* InSwapchain);

    /** Creates the slots and the sprite pipeline */
    TResult<void> CreateObjects();

    /** Creates the layout of the pipeline that draws every pass */
    TResult<void> CreatePipelineLayout();

    /** Creates the pipeline that draws every pass, with the shader Spirv */
    [[nodiscard]] TResult<VkPipeline> CreatePipeline(TArrayView<const uint32> Spirv);

    /** Makes Buffer hold at least Bytes, mapped at Data, with Access from the CPU */
    void Reserve(VkBuffer& Buffer, VmaAllocation& Memory, void*& Data, VkDeviceSize& Capacity, VkDeviceSize Bytes, VkBufferUsageFlags Usage, VmaAllocationCreateFlags Access);

    /** Records the passes of List */
    void RecordPasses(VkCommandBuffer Commands, FFrameSlot& Slot, const struct FDrawList& List);

    /** Adds the GPU times of Slot to the trace */
    void TraceTimes(const FFrameSlot& Slot);

private: // Variables
    /** The device */
    class MVulkanDevice& Device;

    /** The window's images, or null when nothing is shown */
    class MVulkanSwapchain* Swapchain = nullptr;

    /** The frames in flight */
    FFrameSlot Slots[2];

    /** The slot of the current frame */
    int32 Current = 0;

    /** Frames started so far */
    uint64 FrameNumber = 0;

    /** The frame's image, as large as the window */
    TUniquePtr<struct FVulkanImage> FrameImage;

    /** The window image taken for the submitted frame, or unset */
    TOptional<uint32> AcquiredImage;

    /** Where ReadBack finds the frame's pixels */
    VkBuffer ReadBackBuffer = VK_NULL_HANDLE;
    VmaAllocation ReadBackMemory = nullptr;
    void* ReadBackData = nullptr;
    VkDeviceSize ReadBackCapacity = 0;

    /** Draws 3D scenes */
    TUniquePtr<class MVulkanScene> Scene;

    /** The sprite pipeline */
    VkPipelineLayout PipelineLayout = VK_NULL_HANDLE;
    VkPipeline Pipeline = VK_NULL_HANDLE;

    /** True while the UI draws with Vulkan */
    bool bUIStarted = false;
};

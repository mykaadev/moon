#pragma once

#include "Core/CoreMinimal.h"

#include <volk.h>

/** Frames the CPU may record ahead of the GPU */
inline constexpr int32 FramesInFlight = 2;

// The GPU side of each frame: passes, the UI over them and the copy to the window
class MVulkanFrames final
{
public: // Functions
    /** The frames for Device, drawing the meshes Meshes holds */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanFrames>> Create(
        class MVulkanDevice& InDevice, const class MVulkanAssetStore& Meshes, class MVulkanSwapchain* InSwapchain);

    /** Waits for the GPU, then releases everything */
    ~MVulkanFrames();

    MVulkanFrames(const MVulkanFrames&) = delete;
    MVulkanFrames& operator=(const MVulkanFrames&) = delete;

    /** The format of every image drawn into */
    static constexpr VkFormat ColorFormat = VK_FORMAT_R8G8B8A8_UNORM;

    /** Starts a frame Size pixels large: waits for its slot and records the last use's GPU times */
    void BeginFrame(VkExtent2D Size);

    /** The frame's size in pixels; unset before the first frame */
    [[nodiscard]] TOptional<VkExtent2D> GetFrameSize() const;

    /** Records List, then the UI, and sends them to the GPU; bReadBack copies the frame back */
    void Submit(const struct FDrawList& List, struct ImDrawData* UI, bool bReadBack);

    /** Waits for the submitted frame and gives its pixels */
    [[nodiscard]] TResult<struct FImage> ReadBack();

    /** Shows the submitted frame in the window, if there is one */
    void Present();

    /** True once the GPU refused a frame, as when its driver ended; nothing is drawn from then on */
    [[nodiscard]] bool HasStopped() const { return bStopped; }

    /** Makes the pipeline of a pass after the tonemap; passes are numbered in the order they are added */
    TResult<void> AddPostProcess(const struct FPostProcessDesc& Desc);

    /** Uses the shader Name from Spirv as soon as its pipelines are made; on an error the old one stays */
    void ReloadShader(FStringView Name, TArray<uint32> Spirv);

    /** The pipelines that any frame may need */
    [[nodiscard]] const class MVulkanFramePipelines& GetPipelines() const { return *Pipelines; }

    /** The pipelines of 3D scenes, which are made when the first one draws */
    [[nodiscard]] const class MVulkanScenePipelines& GetScenePipelines() const;

    /** What draws the grids of tiles */
    [[nodiscard]] const class MVulkanTiles& GetTiles() const;

    /** Starts a named region of Commands that the GPU times; Name must be a string literal */
    void BeginZone(VkCommandBuffer Commands, const char* Name);

    /** Ends the last region that BeginZone started */
    void EndZone(VkCommandBuffer Commands);

    /** Counts Count draw calls recorded into the frame */
    void CountDraws(int32 Count) { Counts.GpuDraws += Count; }

    /** Counts Count draw calls of cut-out shadow casters recorded into the frame */
    void CountMaskedShadowDraws(int32 Count) { Counts.MaskedShadowDraws += Count; }

    /** The light last read back from the scene drawn into Target */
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

        /** The open regions, innermost last, by their place in Zones; -1 if not timed */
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

    /** What the frame drew, counted for Insights */
    struct FFrameCounts
    {
        /** Draw calls */
        int32 GpuDraws = 0;

        /** Draw calls of cut-out shadow casters, which read their base color */
        int32 MaskedShadowDraws = 0;
    };

    /** The most timestamps a frame takes: two per timed region */
    static constexpr uint32 MaxQueries = 512;

private:
    /** Constructor */
    MVulkanFrames(class MVulkanDevice& InDevice, class MVulkanSwapchain* InSwapchain);

    /** Creates the slots, the sprite pipeline and the scene renderer */
    TResult<void> CreateObjects(const class MVulkanAssetStore& Meshes);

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

    /** Records Pass into Target: scene image, sprite batches with the post processes over them, then the scene's shapes on top. Lights are the
     * pictures of its 2D lights */
    void RecordPass(VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawList& List, const struct FDrawPass& Pass,
        struct FVulkanImage& Target, uint64 ViewKey, TArrayView<const uint32> Lights);

    /** Records the batches from First to before End of Pass, one of List, into Target, lit by Lights. Water among them shows the texture Behind */
    void RecordBatches(VkCommandBuffer Commands, FFrameSlot& Slot, const FDrawList& List, const FDrawPass& Pass, int32 First, int32 End,
        const struct FVulkanImage& Target, TArrayView<const uint32> Lights, uint32 Behind);

    /** The light and the fog over Batch, one of Pass, whose lights are in the pictures Lights */
    [[nodiscard]] static struct FFlatShade GetShade(const FDrawPass& Pass, const struct FDrawBatch& Batch, TArrayView<const uint32> Lights);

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

    /** The pipelines that any frame may need; those who draw with them end first */
    TUniquePtr<class MVulkanFramePipelines> Pipelines;

    /** Draws 3D scenes */
    TUniquePtr<class MVulkanScene> Scene;

    /** Draws the light of 2D scenes */
    TUniquePtr<class MVulkanFlatLights> FlatLights;

    /** Runs the post processes of 2D scenes */
    TUniquePtr<class MVulkanFlatPosts> FlatPosts;

    /** Draws grids of tiles among the sprites */
    TUniquePtr<class MVulkanTiles> Tiles;

    /** True once the GPU refused a frame */
    bool bStopped = false;

    /** True while the UI draws with Vulkan */
    bool bUIStarted = false;

    /** True once a frame had more timed regions than the query pool holds */
    bool bQueriesFull = false;

    /** What the frame drew so far */
    FFrameCounts Counts;
};

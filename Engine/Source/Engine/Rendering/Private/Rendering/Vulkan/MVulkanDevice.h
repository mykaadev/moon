#pragma once

#include "CoreMinimal.h"
#include "Rendering/RenderingTypes.h"
#include "Rendering/Vulkan/FVulkanBarriers.h"

#include <vk_mem_alloc.h>
#include <volk.h>

// An image in GPU memory with its view, as a texture or a render target holds it
struct FVulkanImage final
{
    /** The image */
    VkImage Image = VK_NULL_HANDLE;

    /** Its memory */
    VmaAllocation Allocation = nullptr;

    /** The view that shaders and drawing use */
    VkImageView View = VK_NULL_HANDLE;

    /** Its pixel format */
    VkFormat Format = VK_FORMAT_UNDEFINED;

    /** Width and height of its largest size, in pixels */
    VkExtent2D Extent = VkExtent2D();

    /** How many sizes it holds, each half as large as the one before */
    uint32 MipLevels = 1;

    /** How the commands recorded so far last used it, and in which frame */
    EGpuUse LastUse = EGpuUse::None;
    uint64 UseFrame = 0;

    /** A number no other image had, which names it while its address may be reused */
    uint64 Serial = 0;

    /** Its place among the textures that shaders read; 0 for none */
    uint32 TextureIndex = 0;

    /** True when it is read pixel by pixel where it draws larger than it is, without blending */
    bool bSharpPixels = false;

    /** The descriptor that the UI draws it with, made the first time the UI asks; null before */
    VkDescriptorSet UIDescriptor = VK_NULL_HANDLE;
};

// A buffer in GPU memory, with the address shaders read it at
struct FVulkanBuffer final
{
    /** The buffer */
    VkBuffer Buffer = VK_NULL_HANDLE;

    /** Its memory */
    VmaAllocation Allocation = nullptr;

    /** Where shaders find it */
    VkDeviceAddress Address = 0;

    /** Its size in bytes */
    VkDeviceSize Size = 0;

    /** Its memory as the CPU sees it, when the CPU writes it; else null */
    void* Mapped = nullptr;

    /** How the commands recorded so far last used it, and in which frame */
    EGpuUse LastUse = EGpuUse::None;
    uint64 UseFrame = 0;
};

// One run of an upload's bytes, copied into a GPU buffer. The runs follow each other in the upload
//
//     const FVulkanCopy Copies[] = {FVulkanCopy(Vertices, 0, VertexBytes), FVulkanCopy(Indices, 0, IndexBytes)};
//     Device.Upload(Data, Copies);
struct FVulkanCopy final
{
    /** Constructor */
    FVulkanCopy() = default;

    /** Constructor */
    FVulkanCopy(VkBuffer InTarget, VkDeviceSize InTargetOffset, VkDeviceSize InSize)
        : Target(InTarget)
        , TargetOffset(InTargetOffset)
        , Size(InSize)
    {
    }

    /** The buffer the run goes into */
    VkBuffer Target = VK_NULL_HANDLE;

    /** Where the run goes in Target, in bytes */
    VkDeviceSize TargetOffset = 0;

    /** The run's length in bytes */
    VkDeviceSize Size = 0;
};

// The GPU through Vulkan 1.3: the instance, the device and its graphics queue, GPU memory, and
// every loaded texture in one array that shaders index. Released objects wait until the GPU
// has finished the frames that may still use them
class MVulkanDevice final
{
public: // Functions
    /** Starts Vulkan for Window, or with no window to present to when Window is null. Validation adds the checking
     *  layer when it is installed */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanDevice>> Create(struct SDL_Window* Window, bool bValidation);

    /** Waits for the GPU, then releases everything */
    ~MVulkanDevice();

    MVulkanDevice(const MVulkanDevice&) = delete;
    MVulkanDevice& operator=(const MVulkanDevice&) = delete;

    /** The Vulkan instance */
    [[nodiscard]] VkInstance GetInstance() const { return Instance; }

    /** The GPU */
    [[nodiscard]] VkPhysicalDevice GetPhysicalDevice() const { return PhysicalDevice; }

    /** The logical device */
    [[nodiscard]] VkDevice GetDevice() const { return Device; }

    /** The family of the graphics queue */
    [[nodiscard]] uint32 GetQueueFamily() const { return QueueFamily; }

    /** The graphics queue, which also presents */
    [[nodiscard]] VkQueue GetQueue() const { return Queue; }

    /** The window's surface, or null without a window */
    [[nodiscard]] VkSurfaceKHR GetSurface() const { return Surface; }

    /** The GPU's name, such as "NVIDIA GeForce RTX 4060" */
    [[nodiscard]] const FString& GetName() const { return Name; }

    /** Nanoseconds per GPU timestamp tick */
    [[nodiscard]] float GetTimestampPeriod() const { return TimestampPeriod; }

    /** The widest and tallest image the GPU takes, in pixels */
    [[nodiscard]] uint32 GetMaxImageSize() const { return MaxImageSize; }

    /** True when the GPU can time its work */
    [[nodiscard]] bool CanTimestamp() const { return bTimestamps; }

    /** True when GPU timestamps can be matched to the trace clock */
    [[nodiscard]] bool CanCalibrateTimestamps() const { return bCalibratedTimestamps; }

    /** Reads the GPU clock and the trace clock at once: gives the trace's nanoseconds, and the GPU's ticks in
     *  OutGpuTicks. Unset when the GPU cannot */
    [[nodiscard]] TOptional<int64> GetTraceOffset(uint64& OutGpuTicks) const;

    /** An image of Width by Height pixels with MipLevels sizes, named Label in tools that show GPU objects */
    [[nodiscard]] TResult<TUniquePtr<FVulkanImage>> CreateImage(
        uint32 Width, uint32 Height, VkFormat Format, VkImageUsageFlags Usage, FStringView Label, uint32 MipLevels = 1);

    /** An image of Size pixels that passes draw into and shaders then read, as color or as depth as its Format asks,
     *  among the textures; MoreUsage is what else it is used for. A failure stops the program */
    [[nodiscard]] TUniquePtr<FVulkanImage> MakeTarget(
        VkExtent2D Size, VkFormat Format, FStringView Label, VkImageUsageFlags MoreUsage = 0);

    /** A buffer of Bytes for Usage, named Label. With bMapped the CPU writes it directly; else it lives in GPU memory
     *  and Upload fills it */
    [[nodiscard]] TResult<TUniquePtr<FVulkanBuffer>> CreateBuffer(
        VkDeviceSize Bytes, VkBufferUsageFlags Usage, bool bMapped, FStringView Label);

    /** A buffer of Bytes that the GPU writes and the CPU reads once the frame has finished, named Label */
    [[nodiscard]] TResult<TUniquePtr<FVulkanBuffer>> CreateReadBackBuffer(VkDeviceSize Bytes, FStringView Label);

    /** Makes Buffer hold at least Bytes, growing it Growth times past the ask (4 KB at least); true when made anew */
    bool ReserveBuffer(TUniquePtr<FVulkanBuffer>& Buffer, VkDeviceSize Bytes, VkBufferUsageFlags Usage, bool bMapped,
        FStringView Label, float Growth = 1.5f);

    /** Makes what the CPU wrote into the mapped Buffer visible to the GPU */
    void FlushBuffer(const FVulkanBuffer& Buffer) const;

    /** Makes what the GPU wrote into the mapped Buffer visible to the CPU */
    void InvalidateBuffer(const FVulkanBuffer& Buffer) const;

    /** Copies Data into Buffer, Offset bytes from its start. Waits for the GPU */
    TResult<void> Upload(FVulkanBuffer& Buffer, TArrayView<const uint8> Data, VkDeviceSize Offset = 0);

    /** Copies the runs of Data, one after another, where Copies say, in one submission. Waits for the GPU */
    TResult<void> Upload(TArrayView<const uint8> Data, TArrayView<const FVulkanCopy> Copies);

    /** Copies Source's pixels or blocks into every size of Image, largest first, and leaves it ready for shaders.
     *  Waits for the GPU */
    TResult<void> UploadImage(FVulkanImage& Image, const struct FImage& Source);

    /** The GPU memory Image takes, with the alignment and padding its allocation adds, in bytes */
    [[nodiscard]] uint64 GetImageBytes(const FVulkanImage& Image) const;

    /** The GPU format of images stored as Format, read as sRGB when bSrgb */
    [[nodiscard]] static VkFormat GetTextureFormat(EImageFormat Format, bool bSrgb);

    /** Releases Image once the frames that may use it have finished */
    void ReleaseLater(TUniquePtr<FVulkanImage> Image);

    /** Releases Buffer once the frames that may use it have finished */
    void ReleaseLater(TUniquePtr<FVulkanBuffer> Buffer);

    /** Runs Release once the frames that may use what it gives back have finished */
    void ReleaseLater(TFunction<void()> Release);

    /** Releases what waited for frames up to FinishedFrame, which the GPU has finished, and what those releases
     *  queued for such frames */
    void CollectGarbage(uint64 FinishedFrame);

    /** Counts a new frame; objects released from now wait for it */
    void BeginFrame(uint64 Frame) { CurrentFrame = Frame; }

    /** Puts Image among the textures that shaders read, at a free place; a depth map is read compared, at binding 2 */
    void AddTexture(FVulkanImage& Image);

    /** The layout of the texture array */
    [[nodiscard]] VkDescriptorSetLayout GetTextureLayout() const { return TextureLayout; }

    /** The texture array */
    [[nodiscard]] VkDescriptorSet GetTextureSet() const { return TextureSet; }

    /** True when Format holds depth */
    [[nodiscard]] static bool IsDepthFormat(VkFormat Format);

    /** The part of an image of Format that views and barriers cover: its depth or its colors */
    [[nodiscard]] static VkImageAspectFlags GetAspect(VkFormat Format);

    /** Names Handle for tools such as the validation layer and GPU debuggers */
    void SetName(VkObjectType Type, uint64 Handle, FStringView Label) const;

    /** Starts a named region of Commands, shown by GPU debuggers */
    void BeginLabel(VkCommandBuffer Commands, const char* Label) const;

    /** Ends the last region started on Commands */
    void EndLabel(VkCommandBuffer Commands) const;

    /** Records Record into a command buffer of its own, submits it and waits for it */
    TResult<void> SubmitNow(const TFunction<void(VkCommandBuffer)>& Record);

    /** A command pool of the graphics queue, for commands recorded anew each time; null when Vulkan could not make it */
    [[nodiscard]] VkCommandPool MakeCommandPool() const;

    /** A command buffer of Pool; null when there is no memory for it */
    [[nodiscard]] VkCommandBuffer MakeCommands(VkCommandPool Pool) const;

    /** Starts recording into Commands, which are submitted once */
    static void BeginCommands(VkCommandBuffer Commands);

    /** A semaphore, not signaled; null when Vulkan could not make it */
    [[nodiscard]] VkSemaphore MakeSemaphore() const;

    /** The most textures shaders can read at once */
    static constexpr uint32 MaxTextures = 4096;

    /** Reads a Vulkan list through Function, called once for the count and once to fill the list, after Arguments */
    template <typename ItemType, typename FunctionType, typename... ArgTypes>
    [[nodiscard]] static TArray<ItemType> GetList(FunctionType Function, ArgTypes... Arguments)
    {
        uint32 Count = 0;
        Function(Arguments..., &Count, nullptr);
        TArray<ItemType> Items;
        Items.SetNum(static_cast<int32>(Count));
        Function(Arguments..., &Count, Items.GetData());
        return Items;
    }

private: // Types
    /** Something released, waiting for its frame to finish */
    struct FReleased
    {
        /** The frame that may still use it */
        uint64 Frame = 0;

        /** What gives it back */
        TFunction<void()> Release;
    };

private:
    /** An empty device */
    MVulkanDevice() = default;

    /** Creates the instance with the extensions that Window needs */
    TResult<void> CreateInstance(struct SDL_Window* Window, bool bValidation);

    /** Picks a GPU with Vulkan 1.3 that can draw, and present to the surface if there is one */
    TResult<void> PickPhysicalDevice();

    /** Creates the device, its queue and the allocator */
    TResult<void> CreateDevice();

    /** The extensions the instance needs: those Window needs, and debug names when the driver has them */
    TResult<TArray<const char*>> GetInstanceExtensions(struct SDL_Window* Window);

    /** The checking layer, with bValidation and when it is installed; else none */
    [[nodiscard]] static TArray<const char*> GetValidationLayers(bool bValidation);

    /** True when Candidate has Vulkan 1.3 and every feature the renderer uses */
    [[nodiscard]] static bool HasFeatures(VkPhysicalDevice Candidate);

    /** True when Features has every one of Needed */
    template <typename FeaturesType, size_t Count>
    [[nodiscard]] static bool HasAll(const FeaturesType& Features, VkBool32 FeaturesType::* const (&Needed)[Count]);

    /** Turns on every one of Needed in OutFeatures */
    template <typename FeaturesType, size_t Count>
    static void TurnOn(FeaturesType& OutFeatures, VkBool32 FeaturesType::* const (&Needed)[Count]);

    /** Candidate's first queue family that draws, and presents to the surface if there is one; IndexNone for none */
    [[nodiscard]] int32 FindQueueFamily(VkPhysicalDevice Candidate) const;

    /** Creates the GPU memory allocator */
    TResult<void> CreateAllocator();

    /** Creates the samplers textures are read with */
    TResult<void> CreateSamplers();

    /** Creates the texture array: its layout, pool and set */
    TResult<void> CreateTextureArray();

    /** Creates the texture array, its samplers and the command pool for SubmitNow */
    TResult<void> CreateSharedObjects();

    /** Creates a buffer of Bytes, 16 at least, for Usage in the memory that Flags and Memory ask for, named Label;
     *  finds its shader address when Usage asks for one */
    [[nodiscard]] TResult<TUniquePtr<FVulkanBuffer>> CreateBufferWith(VkDeviceSize Bytes, VkBufferUsageFlags Usage,
        VmaAllocationCreateFlags Flags, VmaMemoryUsage Memory, FStringView Label);

    /** A buffer of Bytes that the CPU writes and copy commands read from */
    [[nodiscard]] TResult<TUniquePtr<FVulkanBuffer>> CreateStagingBuffer(VkDeviceSize Bytes);

    /** Releases Buffer now; the GPU must be done with it */
    void DestroyBuffer(FVulkanBuffer& Buffer);

    /** Releases Image now */
    void DestroyImage(FVulkanImage& Image);

    /** Logs what the validation layer found */
    static VKAPI_ATTR VkBool32 VKAPI_CALL OnValidationMessage(VkDebugUtilsMessageSeverityFlagBitsEXT Severity,
        VkDebugUtilsMessageTypeFlagsEXT Types, const VkDebugUtilsMessengerCallbackDataEXT* Data, void* UserData);

private: // Variables
    /** The instance */
    VkInstance Instance = VK_NULL_HANDLE;

    /** The validation layer's messenger, or null */
    VkDebugUtilsMessengerEXT Messenger = VK_NULL_HANDLE;

    /** The window's surface, or null */
    VkSurfaceKHR Surface = VK_NULL_HANDLE;

    /** The GPU */
    VkPhysicalDevice PhysicalDevice = VK_NULL_HANDLE;

    /** The logical device */
    VkDevice Device = VK_NULL_HANDLE;

    /** The graphics queue's family */
    uint32 QueueFamily = 0;

    /** The graphics queue */
    VkQueue Queue = VK_NULL_HANDLE;

    /** GPU memory */
    VmaAllocator Allocator = nullptr;

    /** The GPU's name */
    FString Name;

    /** Nanoseconds per timestamp tick */
    float TimestampPeriod = 1.0f;

    /** The widest and tallest image the GPU takes, in pixels */
    uint32 MaxImageSize = 4096;

    /** How many samples along a slanted view textures take at most */
    float MaxAnisotropy = 1.0f;

    /** True when debug names and labels are on */
    bool bDebugUtils = false;

    /** True when the graphics queue can write timestamps */
    bool bTimestamps = false;

    /** True when timestamps can be matched to the CPU clock */
    bool bCalibratedTimestamps = false;

    /** The samplers that textures are read with: linear, clamped at the edges, or repeated */
    VkSampler Sampler = VK_NULL_HANDLE;
    VkSampler RepeatSampler = VK_NULL_HANDLE;

    /** The same two for textures whose pixels stay sharp squares where they draw larger */
    VkSampler SharpSampler = VK_NULL_HANDLE;
    VkSampler SharpRepeatSampler = VK_NULL_HANDLE;

    /** The sampler that depth maps are read with: compared with a depth, filtered */
    VkSampler ShadowSampler = VK_NULL_HANDLE;

    /** The texture array's layout, pool and set */
    VkDescriptorSetLayout TextureLayout = VK_NULL_HANDLE;
    VkDescriptorPool TexturePool = VK_NULL_HANDLE;
    VkDescriptorSet TextureSet = VK_NULL_HANDLE;

    /** Places in the texture array that are free again */
    TArray<uint32> FreeTextureIndices;

    /** The next place in the texture array never used */
    uint32 NextTextureIndex = 0;

    /** The serial the next image gets */
    uint64 NextImageSerial = 1;

    /** Commands for SubmitNow */
    VkCommandPool ImmediatePool = VK_NULL_HANDLE;

    /** The frame that the CPU records now */
    uint64 CurrentFrame = 0;

    /** What waits for its frame to finish */
    TArray<FReleased> Released;
};

#pragma once

#include "CoreMinimal.h"

#include <volk.h>
#include <vk_mem_alloc.h>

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
    VkExtent2D Extent{};

    /** How many sizes it holds, each half as large as the one before */
    uint32 MipLevels = 1;

    /** The layout it is in after the commands recorded so far */
    VkImageLayout Layout = VK_IMAGE_LAYOUT_UNDEFINED;

    /** Its place among the textures that shaders read; 0 for none */
    uint32 TextureIndex = 0;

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
};

// The GPU through Vulkan 1.3: the instance, the device and its graphics queue, GPU memory, and
// every loaded texture in one array that shaders index. Released objects wait until the GPU
// has finished the frames that may still use them
class MVulkanDevice final
{
public: // Functions
    /** Starts Vulkan for Window, or with no window to present to when Window is null. Validation adds the checking layer when it is installed */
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

    /** The GPU memory allocator */
    [[nodiscard]] VmaAllocator GetAllocator() const { return Allocator; }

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

    /** Reads the GPU clock and the trace clock at once: gives the trace's nanoseconds, and the GPU's ticks in OutGpuTicks. Unset when the GPU cannot */
    [[nodiscard]] TOptional<int64> GetTraceOffset(uint64& OutGpuTicks) const;

    /** An image of Width by Height pixels with MipLevels sizes, named Label in tools that show GPU objects */
    [[nodiscard]] TResult<TUniquePtr<FVulkanImage>> CreateImage(uint32 Width, uint32 Height, VkFormat Format, VkImageUsageFlags Usage, FStringView Label, uint32 MipLevels = 1);

    /** A buffer of Bytes for Usage, named Label. With bMapped the CPU writes it directly; else it lives in GPU memory and Upload fills it */
    [[nodiscard]] TResult<TUniquePtr<FVulkanBuffer>> CreateBuffer(VkDeviceSize Bytes, VkBufferUsageFlags Usage, bool bMapped, FStringView Label);

    /** A buffer of Bytes that the GPU writes and the CPU reads once the frame has finished, named Label */
    [[nodiscard]] TResult<TUniquePtr<FVulkanBuffer>> CreateReadBackBuffer(VkDeviceSize Bytes, FStringView Label);

    /** Copies Data into the start of Buffer. Waits for the GPU */
    TResult<void> Upload(FVulkanBuffer& Buffer, TArrayView<const uint8> Data);

    /** Copies Pixels, four bytes each, into every size of Image, largest first, and leaves it ready for shaders. Waits for the GPU */
    TResult<void> UploadPixels(FVulkanImage& Image, TArrayView<const uint8> Pixels);

    /** Releases Image once the frames that may use it have finished */
    void ReleaseLater(TUniquePtr<FVulkanImage> Image);

    /** Releases Buffer once the frames that may use it have finished */
    void ReleaseLater(VkBuffer Buffer, VmaAllocation Allocation);

    /** Releases Buffer once the frames that may use it have finished */
    void ReleaseLater(TUniquePtr<FVulkanBuffer> Buffer);

    /** Releases what waited for frames up to Frame, which the GPU has finished */
    void CollectGarbage(uint64 FinishedFrame);

    /** Counts a new frame; objects released from now wait for it */
    void BeginFrame(uint64 Frame) { CurrentFrame = Frame; }

    /** Puts Image among the textures that shaders read, at a free place; a depth map is read compared, at binding 2 */
    void AddTexture(FVulkanImage& Image);

    /** The layout of the texture array */
    [[nodiscard]] VkDescriptorSetLayout GetTextureLayout() const { return TextureLayout; }

    /** The texture array */
    [[nodiscard]] VkDescriptorSet GetTextureSet() const { return TextureSet; }

    /** Records a barrier that moves Image to Layout, with what came before finished */
    static void TransitionImage(VkCommandBuffer Commands, FVulkanImage& Image, VkImageLayout Layout);

    /** Records a barrier that moves the image Image from Old to New layout; Aspect says whether it holds colors or depth */
    static void TransitionImage(VkCommandBuffer Commands, VkImage Image, VkImageLayout Old, VkImageLayout New, VkImageAspectFlags Aspect = VK_IMAGE_ASPECT_COLOR_BIT);

    /** Records a barrier after which every write before is seen by everything after */
    static void WaitForWrites(VkCommandBuffer Commands);

    /** True when Format holds depth */
    [[nodiscard]] static bool IsDepthFormat(VkFormat Format);

    /** Names Handle for tools such as the validation layer and GPU debuggers */
    void SetName(VkObjectType Type, uint64 Handle, FStringView Label) const;

    /** Starts a named region of Commands, shown by GPU debuggers */
    void BeginLabel(VkCommandBuffer Commands, const char* Label) const;

    /** Ends the last region started on Commands */
    void EndLabel(VkCommandBuffer Commands) const;

    /** Records Record into a command buffer of its own, submits it and waits for it */
    TResult<void> SubmitNow(const TFunction<void(VkCommandBuffer)>& Record);

    /** The most textures shaders can read at once */
    static constexpr uint32 MaxTextures = 4096;

private: // Types
    /** Something released, waiting for its frame to finish */
    struct FReleased
    {
        /** The frame that may still use it */
        uint64 Frame = 0;

        /** An image, or null */
        TUniquePtr<FVulkanImage> Image;

        /** A buffer and its memory, or null */
        VkBuffer Buffer = VK_NULL_HANDLE;
        VmaAllocation BufferAllocation = nullptr;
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

    /** Creates the texture array, its sampler and the command pool for SubmitNow */
    TResult<void> CreateSharedObjects();

    /** Releases Image now */
    void DestroyImage(FVulkanImage& Image);

    /** Logs what the validation layer found */
    static VKAPI_ATTR VkBool32 VKAPI_CALL OnValidationMessage(VkDebugUtilsMessageSeverityFlagBitsEXT Severity, VkDebugUtilsMessageTypeFlagsEXT Types, const VkDebugUtilsMessengerCallbackDataEXT* Data, void* UserData);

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

    /** Commands for SubmitNow */
    VkCommandPool ImmediatePool = VK_NULL_HANDLE;

    /** The frame that the CPU records now */
    uint64 CurrentFrame = 0;

    /** What waits for its frame to finish */
    TArray<FReleased> Released;
};

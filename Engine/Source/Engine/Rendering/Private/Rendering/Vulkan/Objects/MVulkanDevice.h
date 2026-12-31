#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Objects/MVulkanPipelineCache.h"

#include <vk_mem_alloc.h>
#include <volk.h>

#include <cstring>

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

// One run of an upload's bytes, copied into a GPU buffer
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

// The GPU through Vulkan 1.3: instance, device, queue, memory and one array of all textures
class MVulkanDevice final
{
public: // Functions
    /** Starts Vulkan as Desc says for Window, or with no window when null */
    [[nodiscard]] static TResult<TUniquePtr<MVulkanDevice>> Create(struct SDL_Window* Window, const struct FRendererDesc& Desc);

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

    /** What pipelines are created with, so that a later start finds them */
    [[nodiscard]] VkPipelineCache GetPipelineCache() const { return Pipelines->Get(); }

    /** Whether this GPU has what 3D scenes need; every GPU here draws 2D */
    [[nodiscard]] bool DrawsScenes() const { return bDrawsScenes; }

    /** Whether it reads textures in blocks of BC7 */
    [[nodiscard]] bool HasCompressedTextures() const { return bCompressedTextures; }

    /** The graphics queue, which also presents */
    [[nodiscard]] VkQueue GetQueue() const { return Queue; }

    /** Gives away the window's surface, which the GPU was picked for; null without a window */
    [[nodiscard]] VkSurfaceKHR TakeSurface() { return std::exchange(Surface, VK_NULL_HANDLE); }

    /** Waits for the GPU and saves the pipelines made so far */
    void PrepareAway();

    /** The GPU's name, such as "NVIDIA GeForce RTX 4060" */
    [[nodiscard]] const FString& GetName() const { return Name; }

    /** Nanoseconds per GPU timestamp tick */
    [[nodiscard]] float GetTimestampPeriod() const { return TimestampPeriod; }

    /** The widest and tallest image the GPU takes, in pixels */
    [[nodiscard]] uint32 GetMaxImageSize() const { return MaxImageSize; }

    /** How many bytes of the GPU's own memory are free, as its driver tells it */
    [[nodiscard]] uint64 GetFreeMemory() const;

    /** The most draws one indirect call may issue */
    [[nodiscard]] uint32 GetMaxIndirectDraws() const { return MaxIndirectDraws; }

    /** True when the GPU can time its work */
    [[nodiscard]] bool CanTimestamp() const { return bTimestamps; }

    /** Reads the GPU and trace clocks at once; gives the trace's nanoseconds and the GPU ticks */
    [[nodiscard]] TOptional<int64> GetTraceOffset(uint64& OutGpuTicks) const;

    /** An image of Width by Height pixels with MipLevels sizes, named Label */
    [[nodiscard]] TResult<TUniquePtr<FVulkanImage>> CreateImage(
        uint32 Width, uint32 Height, VkFormat Format, VkImageUsageFlags Usage, FStringView Label, uint32 MipLevels = 1);

    /** An image of Size pixels that passes draw into and shaders read */
    [[nodiscard]] TUniquePtr<FVulkanImage> MakeTarget(
        VkExtent2D Size, VkFormat Format, FStringView Label, VkImageUsageFlags MoreUsage = 0);

    /** A buffer of Bytes for Usage; with bMapped the CPU writes it, else Upload fills it */
    [[nodiscard]] TResult<TUniquePtr<FVulkanBuffer>> CreateBuffer(
        VkDeviceSize Bytes, VkBufferUsageFlags Usage, bool bMapped, FStringView Label);

    /** A buffer of Bytes that the GPU writes and the CPU reads, named Label */
    [[nodiscard]] TResult<TUniquePtr<FVulkanBuffer>> CreateReadBackBuffer(VkDeviceSize Bytes, FStringView Label);

    /** Makes Buffer hold at least Bytes, growing it Growth times past the ask */
    bool ReserveBuffer(TUniquePtr<FVulkanBuffer>& Buffer, VkDeviceSize Bytes, VkBufferUsageFlags Usage, bool bMapped,
        FStringView Label, float Growth = 1.5f);

    /** Makes what the CPU wrote into the mapped Buffer visible to the GPU */
    void FlushBuffer(const FVulkanBuffer& Buffer) const;

    /** Copies Items, at least one, into Buffer, which grows to hold them; gives its address. For what the CPU makes anew each frame */
    template <typename Type>
    VkDeviceAddress WriteBuffer(TUniquePtr<FVulkanBuffer>& Buffer, TArrayView<const Type> Items, FStringView Label)
    {
        const uint64 Bytes = static_cast<uint64>(Items.Num()) * sizeof(Type);
        ReserveBuffer(Buffer, Bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, Label);
        std::memcpy(Buffer->Mapped, Items.GetData(), Bytes);
        FlushBuffer(*Buffer);
        return Buffer->Address;
    }

    /** Makes what the GPU wrote into the mapped Buffer visible to the CPU */
    void InvalidateBuffer(const FVulkanBuffer& Buffer) const;

    /** Copies Data into Buffer, Offset bytes from its start. Waits for the GPU */
    TResult<void> Upload(FVulkanBuffer& Buffer, TArrayView<const uint8> Data, VkDeviceSize Offset = 0);

    /** Copies the runs of Data to where Copies say, in one submission */
    TResult<void> Upload(TArrayView<const uint8> Data, TArrayView<const FVulkanCopy> Copies);

    /** Copies the runs of Data to where Copies say before the next frame draws. Owner is a number for DropCopies */
    TResult<void> UploadLater(uint64 Owner, TArrayView<const uint8> Data, TArrayView<const FVulkanCopy> Copies);

    /** The same for Bytes bytes that Fill writes into the memory they are copied from; reading that memory is slow */
    TResult<void> UploadLater(uint64 Owner, VkDeviceSize Bytes, TArrayView<const FVulkanCopy> Copies,
        const TFunction<void(uint8*)>& Fill);

    /** Copies Source into every size of Image, largest first, before the next frame draws */
    TResult<void> UploadImage(FVulkanImage& Image, const struct FImage& Source);

    /** Copies Areas of Source's RGBA8 pixels into Image before the next frame draws, then makes its smaller sizes */
    TResult<void> ChangeImage(
        FVulkanImage& Image, const struct FImage& Source, TArrayView<const struct FImageArea> Areas);

    /** Makes Image, which holds nothing yet, one that shaders may read before the next frame draws */
    void MakeReadable(FVulkanImage& Image);

    /** True when copies wait for RecordCopies */
    [[nodiscard]] bool HasCopies() const { return !BufferCopies.IsEmpty() || !ImageCopies.IsEmpty(); }

    /** True while so little waits to be copied that more of it does not hold up the next frame */
    [[nodiscard]] bool HasCopyRoom() const;

    /** Records what UploadLater, UploadImage, ChangeImage and MakeReadable were given since the last call. Gives the buffers it
     * copies from, which live until the GPU has run Commands */
    [[nodiscard]] TArray<TUniquePtr<FVulkanBuffer>> RecordCopies(VkCommandBuffer Commands);

    /** Forgets what waits to be copied for Owner, whose space goes away */
    void DropCopies(uint64 Owner);

    /** The GPU memory Image takes, with the alignment and padding its allocation adds, in bytes */
    [[nodiscard]] uint64 GetImageBytes(const FVulkanImage& Image) const;

    /** The GPU format of images stored as Format, read as sRGB when bSrgb */
    [[nodiscard]] static VkFormat GetTextureFormat(EImageFormat Format, bool bSrgb);

    /** Forgets what waits to be copied into Image, and releases it once the frames that may use it have finished */
    void ReleaseLater(TUniquePtr<FVulkanImage> Image);

    /** Releases Buffer once the frames that may use it have finished */
    void ReleaseLater(TUniquePtr<FVulkanBuffer> Buffer);

    /** Runs Release once the frames that may use what it gives back have finished */
    void ReleaseLater(TFunction<void()> Release);

    /** Releases what waited for frames up to FinishedFrame, and what those releases queued */
    void CollectGarbage(uint64 FinishedFrame);

    /** Counts a new frame; objects released from now wait for it */
    void BeginFrame(uint64 Frame) { CurrentFrame = Frame; }

    /** Puts Image among the textures that shaders read, at a free place */
    void AddTexture(FVulkanImage& Image);

    /** The layout of the texture array */
    [[nodiscard]] VkDescriptorSetLayout GetTextureLayout() const { return TextureLayout; }

    /** The texture array */
    [[nodiscard]] VkDescriptorSet GetTextureSet() const { return TextureSet; }

    /** True when Format holds depth */
    [[nodiscard]] static bool IsDepthFormat(VkFormat Format);

    /** True when Format holds whole numbers, which shaders read as they are and never blend */
    [[nodiscard]] static bool IsNumberFormat(VkFormat Format);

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

    /** A command pool of the graphics queue; null when Vulkan could not make it */
    [[nodiscard]] VkCommandPool MakeCommandPool() const;

    /** A command buffer of Pool; null when there is no memory for it */
    [[nodiscard]] VkCommandBuffer MakeCommands(VkCommandPool Pool) const;

    /** Starts recording into Commands, which are submitted once */
    static void BeginCommands(VkCommandBuffer Commands);

    /** A semaphore, not signaled; null when Vulkan could not make it */
    [[nodiscard]] VkSemaphore MakeSemaphore() const;

    /** The most textures shaders can read at once */
    static constexpr uint32 MaxTextures = 4096;
    static_assert(MaxTextures <= 65536, "The corners of sprites name a texture in 16 bits");

    /** Reads a Vulkan list through Function, called once for the count, once to fill */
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

    /** Bytes that wait to be copied into buffers */
    struct FBufferCopy final
    {
        /** Who the bytes are for, as UploadLater was told */
        uint64 Owner = 0;

        /** The bytes, one run after the other */
        TUniquePtr<FVulkanBuffer> Bytes;

        /** Where each run goes */
        TArray<FVulkanCopy> Runs;
    };

    /** Pixels that wait to be copied into an image */
    struct FImageCopy final
    {
        /** The image they go into */
        FVulkanImage* Image = nullptr;

        /** The pixels, one region after the other; null when the image only becomes readable */
        TUniquePtr<FVulkanBuffer> Pixels;

        /** Where each region goes */
        TArray<VkBufferImageCopy> Regions;

        /** True when the smaller sizes are made from the largest, rather than among Regions */
        bool bMakeSmaller = false;
    };

private:
    /** An empty device */
    MVulkanDevice() = default;

    /** Creates the instance with the extensions that Window needs */
    TResult<void> CreateInstance(struct SDL_Window* Window, bool bValidation);

    /** Picks a GPU with Vulkan 1.3 that can draw, and present to the surface if there is one; with bOnlyBase as if none could draw 3D */
    TResult<void> PickPhysicalDevice(bool bOnlyBase);

    /** Creates the device, its queue and the allocator */
    TResult<void> CreateDevice();

    /** The extensions the instance needs: those Window needs, and debug names when the driver has them */
    TResult<TArray<const char*>> GetInstanceExtensions(struct SDL_Window* Window);

    /** The checking layer, with bValidation and when it is installed; else none */
    [[nodiscard]] static TArray<const char*> GetValidationLayers(bool bValidation);

    /** True when Candidate has Vulkan 1.3 and every feature that the engine itself uses, 2D scenes too */
    [[nodiscard]] static bool HasBaseFeatures(VkPhysicalDevice Candidate);

    /** True when Candidate has what 3D scenes use besides */
    [[nodiscard]] static bool HasSceneFeatures(VkPhysicalDevice Candidate);

    /** True when Features has every one of Needed */
    template <typename FeaturesType, size_t Count>
    [[nodiscard]] static bool HasAll(const FeaturesType& Features, VkBool32 FeaturesType::* const (&Needed)[Count]);

    /** Turns on every one of Needed in OutFeatures */
    template <typename FeaturesType, size_t Count>
    static void TurnOn(FeaturesType& OutFeatures, VkBool32 FeaturesType::* const (&Needed)[Count]);

    /** Candidate's first queue family that draws and presents; IndexNone for none */
    [[nodiscard]] int32 FindQueueFamily(VkPhysicalDevice Candidate) const;

    /** Creates the GPU memory allocator */
    TResult<void> CreateAllocator();

    /** Creates the samplers textures are read with */
    TResult<void> CreateSamplers();

    /** Creates the texture array: its layout, pool and set */
    TResult<void> CreateTextureArray();

    /** Creates the texture array, its samplers and the command pool for SubmitNow */
    TResult<void> CreateSharedObjects();

    /** Creates a buffer of Bytes, 16 at least, for Usage in the memory Flags ask for */
    [[nodiscard]] TResult<TUniquePtr<FVulkanBuffer>> CreateBufferWith(VkDeviceSize Bytes, VkBufferUsageFlags Usage,
        VmaAllocationCreateFlags Flags, VmaMemoryUsage Memory, FStringView Label);

    /** A buffer of Bytes that the CPU writes and copy commands read from */
    [[nodiscard]] TResult<TUniquePtr<FVulkanBuffer>> CreateStagingBuffer(VkDeviceSize Bytes);

    /** Copies what waits at once when it takes much memory, waits for the GPU and frees that memory */
    TResult<void> LimitCopies(VkDeviceSize Added);

    /** Records the copies of Runs, which lie in From one after the other */
    static void RecordRuns(VkCommandBuffer Commands, const FVulkanBuffer& From, TArrayView<const FVulkanCopy> Runs);

    /** Fills every smaller size of Image, a color image being copied into, from the one before, where Changed says that
     * its largest size changed */
    static void RecordSmallerSizes(
        VkCommandBuffer Commands, FVulkanImage& Image, TArrayView<const VkBufferImageCopy> Changed);

    /** The blits that fill the size after Level of Image where Areas of Level changed; makes Areas those of that size */
    [[nodiscard]] static TArray<VkImageBlit> MakeSmallerBlits(
        const FVulkanImage& Image, uint32 Level, TArray<VkRect2D>& Areas);

    /** Width and height of the size Level of Image, in pixels */
    [[nodiscard]] static VkExtent2D GetLevelSize(const FVulkanImage& Image, uint32 Level);

    /** Forgets what waits to be copied into Image, which goes away */
    void DropCopies(const FVulkanImage& Image);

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

    /** The pipelines of earlier starts */
    TUniquePtr<MVulkanPipelineCache> Pipelines;

    /** GPU memory */
    VmaAllocator Allocator = nullptr;

    /** The GPU's name */
    FString Name;

    /** Nanoseconds per timestamp tick */
    float TimestampPeriod = 1.0f;

    /** The widest and tallest image the GPU takes, in pixels */
    uint32 MaxImageSize = 4096;

    /** The most draws one indirect call may issue */
    uint32 MaxIndirectDraws = 65535;

    /** How many samples along a slanted view textures take at most */
    float MaxAnisotropy = 1.0f;

    /** Whether it has what 3D scenes need, the textures in blocks of BC7, and textures that stay sharp at a slant */
    bool bDrawsScenes = false;
    bool bCompressedTextures = false;
    bool bAnisotropy = false;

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

    /** Bytes and pixels to copy before the next frame draws, and how many bytes they take */
    TArray<FBufferCopy> BufferCopies;
    TArray<FImageCopy> ImageCopies;
    VkDeviceSize WaitingBytes = 0;
};

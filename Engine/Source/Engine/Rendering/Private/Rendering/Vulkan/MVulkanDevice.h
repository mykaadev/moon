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
    VkExtent2D Extent{};

    /** How many sizes it holds, each half as large as the one before */
    uint32 MipLevels = 1;

    /** How the commands recorded so far last used it, and in which frame */
    EGpuUse LastUse = EGpuUse::None;
    uint64 UseFrame = 0;

    /** A number no other image had, which names it while its address may be reused */
    uint64 Serial = 0;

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

    /** How the commands recorded so far last used it, and in which frame */
    EGpuUse LastUse = EGpuUse::None;
    uint64 UseFrame = 0;
};

// Where one mesh's vertices and indices lie in the shared mesh pages
struct FMeshRange final
{
    /** The page, or -1 for none */
    int32 Page = -1;

    /** A number no other placed mesh had, which names the mesh while its space may be reused */
    uint32 Serial = 0;

    /** Its first vertex and its first index in the page */
    uint32 FirstVertex = 0;
    uint32 FirstIndex = 0;

    /** The page's records of the space it takes */
    VmaVirtualAllocation Vertices = VK_NULL_HANDLE;
    VmaVirtualAllocation Indices = VK_NULL_HANDLE;

    /** Its first material's slot in the material buffer */
    uint32 FirstMaterial = 0;

    /** The material buffer's record of its slots; null without materials */
    VmaVirtualAllocation Materials = VK_NULL_HANDLE;
};

// How one run of a mesh's triangles looks, as the mesh shader reads it from the material buffer
struct FGpuMaterial final
{
    /** Linear base color and opacity */
    float BaseColor[4] = {1.0f, 1.0f, 1.0f, 1.0f};

    /** The light the surface gives off itself, in nits */
    float Emissive[3] = {};

    /** Points whose coverage is below this are cut out; 0 for a surface drawn whole */
    float AlphaCutoff = 0.0f;

    /** 0 for non-metals, 1 for metals */
    float Metallic = 0.0f;

    /** 0 for a mirror, 1 for chalk */
    float Roughness = 0.5f;

    /** How strongly the normal image tilts the surface */
    float NormalScale = 1.0f;

    /** How much of the occlusion image applies */
    float OcclusionStrength = 1.0f;

    /** The base color image's place among all textures; 0 for none, which reads as plain white */
    uint32 BaseColorTexture = 0;

    /** The normal image's place among all textures; 0 for none */
    uint32 NormalTexture = 0;

    /** The metal (blue) and roughness (green) image's place among all textures; 0 for none */
    uint32 MetalRoughTexture = 0;

    /** The occlusion image's place among all textures; 0 for none */
    uint32 OcclusionTexture = 0;

    /** The emissive image's place among all textures; 0 for none */
    uint32 EmissiveTexture = 0;

    /** How many cells across the images are split into */
    uint32 CellColumns = 1;

    /** How many cells down the images are split into */
    uint32 CellRows = 1;

    /** For a layer, how many times its images repeat across the texture coordinates */
    float Tiling = 1.0f;

    /** How many layers follow in the next slots, each a material of its own whose images blend in; 0 for a plain
     *  material */
    uint32 LayerCount = 0;

    /** The image whose red, green, blue and alpha weigh the layers in order; 0 for none, which weighs them equally */
    uint32 LayerWeightsTexture = 0;

    /** Pads the material to 96 bytes */
    uint32 Unused[2] = {};
};
static_assert(sizeof(FGpuMaterial) == 96, "The mesh shader reads 96 bytes per material");

// What lit drawing reads of a vertex besides its position, in the mesh pages' second stream
struct FMeshAttributes final
{
    /** The direction the surface faces */
    FVector Normal{};

    /** The direction in which the texture's U grows; zero for a mesh without tangents */
    FVector Tangent{};

    /** 1 or -1: which way the texture's V runs from the normal and the tangent; zero without tangents */
    float TangentSign = 0.0f;

    /** The point of the texture */
    FVector2 TextureCoordinate{};
};

// One page of mesh memory: every mesh in it draws from the same buffers, so one call draws many
struct FMeshPage final
{
    /** The vertices' positions, which every pass reads */
    TUniquePtr<FVulkanBuffer> Positions;

    /** The rest of each vertex, which only lit drawing reads */
    TUniquePtr<FVulkanBuffer> Attributes;

    /** Indices, each counted from its mesh's first vertex */
    TUniquePtr<FVulkanBuffer> Indices;

    /** Which vertices and which indices are taken */
    VmaVirtualBlock VertexSpace = VK_NULL_HANDLE;
    VmaVirtualBlock IndexSpace = VK_NULL_HANDLE;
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

    /** Places a mesh in a mesh page with room and its Materials in the material buffer; waits for the GPU. Tangents
     *  may be empty. Only on the thread that made the device */
    [[nodiscard]] TResult<FMeshRange> AllocateMesh(TArrayView<const struct FMeshVertex> Vertices,
        TArrayView<const struct FMeshTangent> Tangents, TArrayView<const uint32> Indices,
        TArrayView<const FGpuMaterial> Materials = {});

    /** Gives Range's space and material slots back once the frames that may use them have finished */
    void ReleaseLater(const FMeshRange& Range);

    /** The mesh page Index */
    [[nodiscard]] const FMeshPage& GetMeshPage(int32 Index) const { return *MeshPages[Index]; }

    /** The buffer every placed mesh's materials lie in, which the mesh shader reads by slot */
    [[nodiscard]] const FVulkanBuffer& GetMaterialBuffer() const { return *MaterialBuffer; }

    /** The bytes of the material buffer that placed meshes take */
    [[nodiscard]] uint64 GetMaterialBytes() const;

    /** How many materials the material buffer holds */
    static constexpr uint32 MaxMaterials = 16384;

    /** Copies Source's pixels or blocks into every size of Image, largest first, leaves it ready for shaders, and
     *  counts it among the resident textures as TextureName. Waits for the GPU */
    TResult<void> UploadImage(FVulkanImage& Image, const struct FImage& Source, FStringView TextureName);

    /** The textures UploadImage filled that are not destroyed yet, by image serial */
    [[nodiscard]] const TMap<uint64, FResidentTexture>& GetResidentTextures() const { return ResidentTextures; }

    /** The GPU format of images stored as Format, read as sRGB when bSrgb */
    [[nodiscard]] static VkFormat GetTextureFormat(EImageFormat Format, bool bSrgb);

    /** Releases Image once the frames that may use it have finished */
    void ReleaseLater(TUniquePtr<FVulkanImage> Image);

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

    /** Records a barrier that moves the image Image from Old to New layout; Aspect says whether it holds colors or
     *  depth */
    static void TransitionImage(VkCommandBuffer Commands, VkImage Image, VkImageLayout Old, VkImageLayout New,
        VkImageAspectFlags Aspect = VK_IMAGE_ASPECT_COLOR_BIT);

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

        /** An image, or null */
        TUniquePtr<FVulkanImage> Image;

        /** A buffer, or null */
        TUniquePtr<FVulkanBuffer> Buffer;

        /** A mesh's space in a page, or none */
        FMeshRange Mesh;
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

    /** Candidate's first queue family that draws, and presents to the surface if there is one; IndexNone for none */
    [[nodiscard]] int32 FindQueueFamily(VkPhysicalDevice Candidate) const;

    /** Creates the GPU memory allocator */
    TResult<void> CreateAllocator();

    /** Creates the samplers textures are read with */
    TResult<void> CreateSamplers();

    /** Creates the texture array: its layout, pool and set */
    TResult<void> CreateTextureArray();

    /** Creates the texture array, its samplers, the command pool for SubmitNow and the material buffer */
    TResult<void> CreateSharedObjects();

    /** Creates a buffer as Info and Memory describe, named Label; finds its shader address when Info asks for one */
    [[nodiscard]] TResult<TUniquePtr<FVulkanBuffer>> CreateBufferWith(
        const VkBufferCreateInfo& Info, const VmaAllocationCreateInfo& Memory, FStringView Label);

    /** A buffer of Bytes that the CPU writes and copy commands read from */
    [[nodiscard]] TResult<TUniquePtr<FVulkanBuffer>> CreateStagingBuffer(VkDeviceSize Bytes);

    /** Releases Buffer now */
    void DestroyBuffer(FVulkanBuffer& Buffer);

    /** Releases Image now */
    void DestroyImage(FVulkanImage& Image);

    /** Places Range's materials in the material buffer, Count slots side by side */

    /** Reserves Count side-by-side slots in the material buffer for Range; fails when the buffer is full */
    TResult<void> AllocateMaterials(FMeshRange& Range, int32 Count);

    /** Places Range's vertices and indices in the first mesh page with room, made when none has */
    TResult<void> AllocateMeshSpace(FMeshRange& Range, int32 VertexCount, int32 IndexCount);

    /** Copies a mesh's Vertices, Tangents, Indices and Materials to where Range places them. Waits for the GPU */
    TResult<void> UploadMesh(const FMeshRange& Range, TArrayView<const struct FMeshVertex> Vertices,
        TArrayView<const struct FMeshTangent> Tangents, TArrayView<const uint32> Indices,
        TArrayView<const FGpuMaterial> Materials);

    /** Gives Range's space and material slots back now */
    void FreeMesh(const FMeshRange& Range);

    /** A new mesh page with room for at least VertexCount vertices and IndexCount indices */
    TResult<TUniquePtr<FMeshPage>> CreateMeshPage(uint64 VertexCount, uint64 IndexCount);

    /** Releases Page's buffers once the GPU is done with them, and its records of the space taken now */
    void DestroyMeshPage(FMeshPage& Page);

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

    /** The textures UploadImage filled that are not destroyed yet, by image serial */
    TMap<uint64, FResidentTexture> ResidentTextures;

    /** Commands for SubmitNow */
    VkCommandPool ImmediatePool = VK_NULL_HANDLE;

    /** The frame that the CPU records now */
    uint64 CurrentFrame = 0;

    /** What waits for its frame to finish */
    TArray<FReleased> Released;

    /** The mesh pages, made as meshes need them */
    TArray<TUniquePtr<FMeshPage>> MeshPages;

    /** The serial the next placed mesh gets */
    uint32 NextMeshSerial = 1;

    /** Every placed mesh's materials, and which of its slots are taken */
    TUniquePtr<FVulkanBuffer> MaterialBuffer;
    VmaVirtualBlock MaterialSpace = VK_NULL_HANDLE;
};

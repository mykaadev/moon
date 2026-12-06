#include "Rendering/Vulkan/MVulkanDevice.h"

#include "Images/Data/FImage.h"
#include "Images/Library/FImages.h"
#include "Meshes/MeshesTypes.h"

#include "Profiling/Library/FTrace.h"

#include <SDL3/SDL.h>
#include <SDL3/SDL_vulkan.h>
#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include <chrono>
#include <cstring>
#if defined(_WIN32)
    #include <windows.h>
#endif

static constexpr FLogCategory LogVulkan{"Vulkan"};

// The layer that checks every Vulkan call, when it is installed
static constexpr const char* ValidationLayer = "VK_LAYER_KHRONOS_validation";

// The most samples along a slanted view that textures take, when the GPU allows as many
static constexpr float MostAnisotropy = 16.0f;

TResult<TUniquePtr<MVulkanDevice>> MVulkanDevice::Create(SDL_Window* Window, bool bValidation)
{
    if (volkInitialize() != VK_SUCCESS)
    {
        return MakeError("Cannot find Vulkan: install a graphics driver with Vulkan 1.3.");
    }
    TUniquePtr<MVulkanDevice> Device(new MVulkanDevice());
    if (const TResult<void> Result = Device->CreateInstance(Window, bValidation); Result.IsError())
    {
        return Result.GetError();
    }
    if (Window != nullptr && !SDL_Vulkan_CreateSurface(Window, Device->Instance, nullptr, &Device->Surface))
    {
        return MakeError("Cannot create the window's Vulkan surface: {}.", SDL_GetError());
    }
    if (const TResult<void> Result = Device->PickPhysicalDevice(); Result.IsError())
    {
        return Result.GetError();
    }
    if (const TResult<void> Result = Device->CreateDevice(); Result.IsError())
    {
        return Result.GetError();
    }
    if (const TResult<void> Result = Device->CreateSharedObjects(); Result.IsError())
    {
        return Result.GetError();
    }
    FLog::Info(LogVulkan, "Using {} through Vulkan 1.3{}.", Device->Name, Device->Surface == VK_NULL_HANDLE ? ", with no window to show" : "");
    return Device;
}

MVulkanDevice::~MVulkanDevice()
{
    if (Device != VK_NULL_HANDLE)
    {
        vkDeviceWaitIdle(Device);
        ReleaseLater(MoveTemp(MaterialBuffer));
        for (TUniquePtr<FMeshPage>& Page : MeshPages)
        {
            ReleaseLater(MoveTemp(Page->Positions));
            ReleaseLater(MoveTemp(Page->Attributes));
            ReleaseLater(MoveTemp(Page->Indices));
        }
        CollectGarbage(UINT64_MAX);
        for (TUniquePtr<FMeshPage>& Page : MeshPages)
        {
            vmaClearVirtualBlock(Page->VertexSpace);
            vmaClearVirtualBlock(Page->IndexSpace);
            vmaDestroyVirtualBlock(Page->VertexSpace);
            vmaDestroyVirtualBlock(Page->IndexSpace);
        }
        MeshPages.Clear();
        if (MaterialSpace != VK_NULL_HANDLE)
        {
            vmaClearVirtualBlock(MaterialSpace);
            vmaDestroyVirtualBlock(MaterialSpace);
        }
        vkDestroyCommandPool(Device, ImmediatePool, nullptr);
        vkDestroyDescriptorPool(Device, TexturePool, nullptr);
        vkDestroyDescriptorSetLayout(Device, TextureLayout, nullptr);
        vkDestroySampler(Device, Sampler, nullptr);
        vkDestroySampler(Device, RepeatSampler, nullptr);
        vkDestroySampler(Device, ShadowSampler, nullptr);
        if (Allocator != nullptr)
        {
            vmaDestroyAllocator(Allocator);
        }
        vkDestroyDevice(Device, nullptr);
    }
    if (Instance != VK_NULL_HANDLE)
    {
        if (Surface != VK_NULL_HANDLE)
        {
            vkDestroySurfaceKHR(Instance, Surface, nullptr);
        }
        if (Messenger != VK_NULL_HANDLE)
        {
            vkDestroyDebugUtilsMessengerEXT(Instance, Messenger, nullptr);
        }
        vkDestroyInstance(Instance, nullptr);
    }
}

TOptional<int64> MVulkanDevice::GetTraceOffset(uint64& OutGpuTicks) const
{
    if (!bCalibratedTimestamps)
    {
        return {};
    }
#if defined(_WIN32)
    static constexpr VkTimeDomainKHR CpuDomain = VK_TIME_DOMAIN_QUERY_PERFORMANCE_COUNTER_KHR;
#else
    static constexpr VkTimeDomainKHR CpuDomain = VK_TIME_DOMAIN_CLOCK_MONOTONIC_KHR;
#endif
    const VkCalibratedTimestampInfoKHR Infos[] = {
        {.sType = VK_STRUCTURE_TYPE_CALIBRATED_TIMESTAMP_INFO_KHR, .timeDomain = VK_TIME_DOMAIN_DEVICE_KHR},
        {.sType = VK_STRUCTURE_TYPE_CALIBRATED_TIMESTAMP_INFO_KHR, .timeDomain = CpuDomain},
    };
    uint64 Timestamps[2] = {};
    uint64 Deviation = 0;
    const uint64 TraceNow = FTrace::Now();
    const int64 SteadyNow = std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now().time_since_epoch()).count();
    if (vkGetCalibratedTimestampsKHR(Device, 2, Infos, Timestamps, &Deviation) != VK_SUCCESS)
    {
        return {};
    }
    // The CPU clock's reading as trace time: the trace clock counts from its own start on the same clock
#if defined(_WIN32)
    LARGE_INTEGER Frequency;
    QueryPerformanceFrequency(&Frequency);
    const int64 CpuNanoseconds = static_cast<int64>(static_cast<double>(Timestamps[1]) * 1.0e9 / static_cast<double>(Frequency.QuadPart));
#else
    const int64 CpuNanoseconds = static_cast<int64>(Timestamps[1]);
#endif
    OutGpuTicks = Timestamps[0];
    return CpuNanoseconds - (SteadyNow - static_cast<int64>(TraceNow));
}

TResult<TUniquePtr<FVulkanImage>> MVulkanDevice::CreateImage(uint32 Width, uint32 Height, VkFormat Format, VkImageUsageFlags Usage, FStringView Label, uint32 MipLevels)
{
    TUniquePtr<FVulkanImage> Image = MakeUnique<FVulkanImage>();
    Image->Format = Format;
    Image->Extent = {FMath::Max(Width, 1u), FMath::Max(Height, 1u)};
    Image->Serial = NextImageSerial++;
    Image->MipLevels = FMath::Max(MipLevels, 1u);
    const VkImageCreateInfo ImageInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO,
        .imageType = VK_IMAGE_TYPE_2D,
        .format = Format,
        .extent = {Image->Extent.width, Image->Extent.height, 1},
        .mipLevels = Image->MipLevels,
        .arrayLayers = 1,
        .samples = VK_SAMPLE_COUNT_1_BIT,
        .tiling = VK_IMAGE_TILING_OPTIMAL,
        .usage = Usage,
        .sharingMode = VK_SHARING_MODE_EXCLUSIVE,
        .initialLayout = VK_IMAGE_LAYOUT_UNDEFINED,
    };
    const VmaAllocationCreateInfo MemoryInfo{.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE};
    if (vmaCreateImage(Allocator, &ImageInfo, &MemoryInfo, &Image->Image, &Image->Allocation, nullptr) != VK_SUCCESS)
    {
        return MakeError("Cannot create a {}x{} GPU image for '{}'.", Width, Height, Label);
    }
    const VkImageViewCreateInfo ViewInfo{
        .sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO,
        .image = Image->Image,
        .viewType = VK_IMAGE_VIEW_TYPE_2D,
        .format = Format,
        .subresourceRange = {static_cast<VkImageAspectFlags>(IsDepthFormat(Format) ? VK_IMAGE_ASPECT_DEPTH_BIT : VK_IMAGE_ASPECT_COLOR_BIT), 0, VK_REMAINING_MIP_LEVELS, 0, 1},
    };
    if (vkCreateImageView(Device, &ViewInfo, nullptr, &Image->View) != VK_SUCCESS)
    {
        DestroyImage(*Image);
        return MakeError("Cannot create the view of the GPU image for '{}'.", Label);
    }
    SetName(VK_OBJECT_TYPE_IMAGE, reinterpret_cast<uint64>(Image->Image), Label);
    return Image;
}

TResult<void> MVulkanDevice::UploadImage(FVulkanImage& Image, const FImage& Source, FStringView TextureName)
{
    // One region per size, each right after the one before in the buffer; a block format rounds each size up to whole blocks
    const TArrayView<const uint8> Pixels = Source.Pixels;
    const VkDeviceSize Bytes = static_cast<VkDeviceSize>(Pixels.Num());
    TArray<VkBufferImageCopy> Regions;
    VkDeviceSize Offset = 0;
    for (uint32 Level = 0; Level < Image.MipLevels && Level < 32; ++Level)
    {
        const uint32 Width = FMath::Max(Image.Extent.width >> Level, 1u);
        const uint32 Height = FMath::Max(Image.Extent.height >> Level, 1u);
        Regions.Add({.bufferOffset = Offset, .imageSubresource = {VK_IMAGE_ASPECT_COLOR_BIT, Level, 0, 1}, .imageExtent = {Width, Height, 1}});
        Offset += static_cast<VkDeviceSize>(FImages::GetByteCount(static_cast<int32>(Width), static_cast<int32>(Height), 1, Source.Format));
    }
    if (Offset != Bytes || Regions.Num() != static_cast<int32>(Image.MipLevels))
    {
        return MakeError("{} bytes of {} do not fill the {} sizes of a {}x{} image.", Bytes, FImages::GetFormatName(Source.Format), Image.MipLevels, Image.Extent.width, Image.Extent.height);
    }

    const VkBufferCreateInfo BufferInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = Bytes, .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
    const VmaAllocationCreateInfo MemoryInfo{.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT, .usage = VMA_MEMORY_USAGE_AUTO};
    VkBuffer Staging = VK_NULL_HANDLE;
    VmaAllocation StagingMemory = nullptr;
    VmaAllocationInfo StagingInfo{};
    if (vmaCreateBuffer(Allocator, &BufferInfo, &MemoryInfo, &Staging, &StagingMemory, &StagingInfo) != VK_SUCCESS)
    {
        return MakeError("Cannot create a {} byte upload buffer.", Bytes);
    }
    std::memcpy(StagingInfo.pMappedData, Pixels.GetData(), Pixels.Num());
    vmaFlushAllocation(Allocator, StagingMemory, 0, VK_WHOLE_SIZE);

    const TResult<void> Result = SubmitNow([this, &Image, &Regions, Staging](VkCommandBuffer Commands)
        {
        const FGpuAccess Written[] = {{.Image = &Image, .Use = EGpuUse::TransferWrite}};
        FVulkanBarriers::Use(Commands, CurrentFrame, Written);
        vkCmdCopyBufferToImage(Commands, Staging, Image.Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, static_cast<uint32>(Regions.Num()), Regions.GetData());
        const FGpuAccess Read[] = {{.Image = &Image, .Use = EGpuUse::ShaderRead}};
        FVulkanBarriers::Use(Commands, CurrentFrame, Read); });
    vmaDestroyBuffer(Allocator, Staging, StagingMemory);
    if (Result.IsError())
    {
        return Result;
    }
    // The GPU memory the image takes, with the alignment and padding its allocation adds
    VmaAllocationInfo Allocation{};
    vmaGetAllocationInfo(Allocator, Image.Allocation, &Allocation);
    ResidentTextures.Add(Image.Serial, FResidentTexture{.Name = FString(TextureName), .Format = Source.Format, .bSrgb = Source.bSrgb, .Width = Source.Width, .Height = Source.Height, .MipCount = Source.MipCount, .Bytes = static_cast<int64>(Allocation.size)});
    return {};
}

VkFormat MVulkanDevice::GetTextureFormat(EImageFormat Format, bool bSrgb)
{
    if (Format == EImageFormat::Bc7)
    {
        return bSrgb ? VK_FORMAT_BC7_SRGB_BLOCK : VK_FORMAT_BC7_UNORM_BLOCK;
    }
    return bSrgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
}

void MVulkanDevice::ReleaseLater(TUniquePtr<FVulkanImage> Image)
{
    if (Image.IsValid())
    {
        Released.Add(FReleased{.Frame = CurrentFrame, .Image = MoveTemp(Image)});
    }
}

TResult<TUniquePtr<FVulkanBuffer>> MVulkanDevice::CreateBuffer(VkDeviceSize Bytes, VkBufferUsageFlags Usage, bool bMapped, FStringView Label)
{
    TUniquePtr<FVulkanBuffer> Buffer = MakeUnique<FVulkanBuffer>();
    Buffer->Size = FMath::Max<VkDeviceSize>(Bytes, 16);
    const VkBufferCreateInfo BufferInfo{
        .sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO,
        .size = Buffer->Size,
        .usage = Usage | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | (bMapped ? 0u : static_cast<VkBufferUsageFlags>(VK_BUFFER_USAGE_TRANSFER_DST_BIT)),
    };
    const VmaAllocationCreateInfo MemoryInfo{
        .flags = bMapped ? static_cast<VmaAllocationCreateFlags>(VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT) : 0u,
        .usage = bMapped ? VMA_MEMORY_USAGE_AUTO : VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE,
    };
    VmaAllocationInfo Info{};
    if (vmaCreateBuffer(Allocator, &BufferInfo, &MemoryInfo, &Buffer->Buffer, &Buffer->Allocation, &Info) != VK_SUCCESS)
    {
        return MakeError("Cannot create a {} byte GPU buffer for '{}'.", Buffer->Size, Label);
    }
    Buffer->Mapped = Info.pMappedData;
    const VkBufferDeviceAddressInfo AddressInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = Buffer->Buffer};
    Buffer->Address = vkGetBufferDeviceAddress(Device, &AddressInfo);
    SetName(VK_OBJECT_TYPE_BUFFER, reinterpret_cast<uint64>(Buffer->Buffer), Label);
    return Buffer;
}

TResult<TUniquePtr<FVulkanBuffer>> MVulkanDevice::CreateReadBackBuffer(VkDeviceSize Bytes, FStringView Label)
{
    TUniquePtr<FVulkanBuffer> Buffer = MakeUnique<FVulkanBuffer>();
    Buffer->Size = FMath::Max<VkDeviceSize>(Bytes, 16);
    const VkBufferCreateInfo BufferInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = Buffer->Size, .usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT};
    const VmaAllocationCreateInfo MemoryInfo{.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT, .usage = VMA_MEMORY_USAGE_AUTO};
    VmaAllocationInfo Info{};
    if (vmaCreateBuffer(Allocator, &BufferInfo, &MemoryInfo, &Buffer->Buffer, &Buffer->Allocation, &Info) != VK_SUCCESS)
    {
        return MakeError("Cannot create a {} byte read-back buffer for '{}'.", Buffer->Size, Label);
    }
    Buffer->Mapped = Info.pMappedData;
    const VkBufferDeviceAddressInfo AddressInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO, .buffer = Buffer->Buffer};
    Buffer->Address = vkGetBufferDeviceAddress(Device, &AddressInfo);
    SetName(VK_OBJECT_TYPE_BUFFER, reinterpret_cast<uint64>(Buffer->Buffer), Label);
    return Buffer;
}

bool MVulkanDevice::ReserveBuffer(TUniquePtr<FVulkanBuffer>& Buffer, VkDeviceSize Bytes, VkBufferUsageFlags Usage, bool bMapped, FStringView Label, float Growth)
{
    if (Buffer.IsValid() && Buffer->Size >= Bytes)
    {
        return false;
    }
    ReleaseLater(MoveTemp(Buffer));
    const VkDeviceSize Grown = static_cast<VkDeviceSize>(static_cast<double>(Bytes) * Growth);
    TResult<TUniquePtr<FVulkanBuffer>> Created = CreateBuffer(FMath::Max<VkDeviceSize>(Grown, 4096), Usage, bMapped, Label);
    ENGINE_CHECKF(Created.IsOk(), "{}", Created.GetError().Message);
    Buffer = Created.StealValue();
    return true;
}

void MVulkanDevice::FlushBuffer(const FVulkanBuffer& Buffer) const
{
    vmaFlushAllocation(Allocator, Buffer.Allocation, 0, VK_WHOLE_SIZE);
}

void MVulkanDevice::InvalidateBuffer(const FVulkanBuffer& Buffer) const
{
    vmaInvalidateAllocation(Allocator, Buffer.Allocation, 0, VK_WHOLE_SIZE);
}

TResult<void> MVulkanDevice::Upload(FVulkanBuffer& Buffer, TArrayView<const uint8> Data, VkDeviceSize Offset)
{
    if (Data.IsEmpty())
    {
        return {};
    }
    const VkDeviceSize Bytes = static_cast<VkDeviceSize>(Data.Num());
    const VkBufferCreateInfo BufferInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = Bytes, .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
    const VmaAllocationCreateInfo MemoryInfo{.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT, .usage = VMA_MEMORY_USAGE_AUTO};
    VkBuffer Staging = VK_NULL_HANDLE;
    VmaAllocation StagingMemory = nullptr;
    VmaAllocationInfo StagingInfo{};
    if (vmaCreateBuffer(Allocator, &BufferInfo, &MemoryInfo, &Staging, &StagingMemory, &StagingInfo) != VK_SUCCESS)
    {
        return MakeError("Cannot create a {} byte upload buffer.", Bytes);
    }
    std::memcpy(StagingInfo.pMappedData, Data.GetData(), Data.Num());
    vmaFlushAllocation(Allocator, StagingMemory, 0, VK_WHOLE_SIZE);
    const TResult<void> Result = SubmitNow([&Buffer, Staging, Bytes, Offset](VkCommandBuffer Commands)
        {
        const VkBufferCopy Region{.dstOffset = Offset, .size = FMath::Min(Bytes, Buffer.Size - FMath::Min(Offset, Buffer.Size))};
        vkCmdCopyBuffer(Commands, Staging, Buffer.Buffer, 1, &Region); });
    vmaDestroyBuffer(Allocator, Staging, StagingMemory);
    return Result;
}

TResult<FMeshRange> MVulkanDevice::AllocateMesh(TArrayView<const FMeshVertex> Vertices, TArrayView<const FMeshTangent> Tangents, TArrayView<const uint32> Indices, TArrayView<const FGpuMaterial> Materials)
{
    // The materials' slots side by side, so a section's slot is the first plus its number
    FMeshRange Range;
    VkDeviceSize FirstMaterial = 0;
    if (!Materials.IsEmpty())
    {
        const VmaVirtualAllocationCreateInfo MaterialRequest{.size = static_cast<VkDeviceSize>(Materials.Num())};
        if (vmaVirtualAllocate(MaterialSpace, &MaterialRequest, &Range.Materials, &FirstMaterial) != VK_SUCCESS)
        {
            return MakeError("The material buffer is full: {} more materials do not fit among {} slots, {} bytes of which are taken.", Materials.Num(), MaxMaterials, GetMaterialBytes());
        }
        Range.FirstMaterial = static_cast<uint32>(FirstMaterial);
    }

    // The first page with room for both, else a new one
    const VmaVirtualAllocationCreateInfo VertexRequest{.size = static_cast<VkDeviceSize>(Vertices.Num())};
    const VmaVirtualAllocationCreateInfo IndexRequest{.size = static_cast<VkDeviceSize>(Indices.Num())};
    VkDeviceSize FirstVertex = 0;
    VkDeviceSize FirstIndex = 0;
    for (int32 Page = 0; Page <= MeshPages.Num() && Range.Page < 0; ++Page)
    {
        if (Page == MeshPages.Num())
        {
            TResult<TUniquePtr<FMeshPage>> Created = CreateMeshPage(static_cast<uint64>(Vertices.Num()), static_cast<uint64>(Indices.Num()));
            if (Created.IsError())
            {
                if (Range.Materials != VK_NULL_HANDLE)
                {
                    vmaVirtualFree(MaterialSpace, Range.Materials);
                }
                return Created.GetError();
            }
            MeshPages.Add(Created.StealValue());
        }
        FMeshPage& Candidate = *MeshPages[Page];
        if (vmaVirtualAllocate(Candidate.VertexSpace, &VertexRequest, &Range.Vertices, &FirstVertex) != VK_SUCCESS)
        {
            continue;
        }
        if (vmaVirtualAllocate(Candidate.IndexSpace, &IndexRequest, &Range.Indices, &FirstIndex) != VK_SUCCESS)
        {
            vmaVirtualFree(Candidate.VertexSpace, Range.Vertices);
            Range.Vertices = VK_NULL_HANDLE;
            continue;
        }
        Range.Page = Page;
    }
    Range.FirstVertex = static_cast<uint32>(FirstVertex);
    Range.FirstIndex = static_cast<uint32>(FirstIndex);
    Range.Serial = NextMeshSerial++;

    // One staging buffer holds the positions, then the rest of each vertex, then the indices, then the materials
    FMeshPage& Page = *MeshPages[Range.Page];
    const VkDeviceSize PositionBytes = static_cast<VkDeviceSize>(Vertices.Num()) * sizeof(FVector);
    const VkDeviceSize AttributeBytes = static_cast<VkDeviceSize>(Vertices.Num()) * sizeof(FMeshAttributes);
    const VkDeviceSize IndexBytes = static_cast<VkDeviceSize>(Indices.Num()) * sizeof(uint32);
    const VkDeviceSize MaterialBytes = static_cast<VkDeviceSize>(Materials.Num()) * sizeof(FGpuMaterial);
    const VkBufferCreateInfo BufferInfo{.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO, .size = PositionBytes + AttributeBytes + IndexBytes + MaterialBytes, .usage = VK_BUFFER_USAGE_TRANSFER_SRC_BIT};
    const VmaAllocationCreateInfo MemoryInfo{.flags = VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT, .usage = VMA_MEMORY_USAGE_AUTO};
    VkBuffer Staging = VK_NULL_HANDLE;
    VmaAllocation StagingMemory = nullptr;
    VmaAllocationInfo StagingInfo{};
    TResult<void> Result;
    if (vmaCreateBuffer(Allocator, &BufferInfo, &MemoryInfo, &Staging, &StagingMemory, &StagingInfo) != VK_SUCCESS)
    {
        Result = MakeError("Cannot create a {} byte upload buffer.", BufferInfo.size);
    }
    else
    {
        uint8* const Bytes = static_cast<uint8*>(StagingInfo.pMappedData);
        FVector* const Positions = reinterpret_cast<FVector*>(Bytes);
        FMeshAttributes* const Attributes = reinterpret_cast<FMeshAttributes*>(Bytes + PositionBytes);
        const bool bTangents = Tangents.Num() == Vertices.Num();
        for (int32 Index = 0; Index < Vertices.Num(); ++Index)
        {
            Positions[Index] = Vertices[Index].Position;
            Attributes[Index] = {.Normal = Vertices[Index].Normal, .TextureCoordinate = Vertices[Index].TextureCoordinate};
            if (bTangents)
            {
                Attributes[Index].Tangent = Tangents[Index].Direction;
                Attributes[Index].TangentSign = Tangents[Index].Sign;
            }
        }
        std::memcpy(Bytes + PositionBytes + AttributeBytes, Indices.GetData(), IndexBytes);
        if (MaterialBytes > 0)
        {
            std::memcpy(Bytes + PositionBytes + AttributeBytes + IndexBytes, Materials.GetData(), MaterialBytes);
        }
        vmaFlushAllocation(Allocator, StagingMemory, 0, VK_WHOLE_SIZE);
        Result = SubmitNow([this, &Page, Staging, FirstVertex, FirstIndex, FirstMaterial, PositionBytes, AttributeBytes, IndexBytes, MaterialBytes](VkCommandBuffer Commands)
            {
            if (MaterialBytes > 0)
            {
                const VkBufferCopy MaterialRegion{.srcOffset = PositionBytes + AttributeBytes + IndexBytes, .dstOffset = FirstMaterial * sizeof(FGpuMaterial), .size = MaterialBytes};
                vkCmdCopyBuffer(Commands, Staging, MaterialBuffer->Buffer, 1, &MaterialRegion);
            }
            const VkBufferCopy PositionRegion{.srcOffset = 0, .dstOffset = FirstVertex * sizeof(FVector), .size = PositionBytes};
            const VkBufferCopy AttributeRegion{.srcOffset = PositionBytes, .dstOffset = FirstVertex * sizeof(FMeshAttributes), .size = AttributeBytes};
            const VkBufferCopy IndexRegion{.srcOffset = PositionBytes + AttributeBytes, .dstOffset = FirstIndex * sizeof(uint32), .size = IndexBytes};
            vkCmdCopyBuffer(Commands, Staging, Page.Positions->Buffer, 1, &PositionRegion);
            vkCmdCopyBuffer(Commands, Staging, Page.Attributes->Buffer, 1, &AttributeRegion);
            vkCmdCopyBuffer(Commands, Staging, Page.Indices->Buffer, 1, &IndexRegion); });
        vmaDestroyBuffer(Allocator, Staging, StagingMemory);
    }
    if (Result.IsError())
    {
        vmaVirtualFree(Page.VertexSpace, Range.Vertices);
        vmaVirtualFree(Page.IndexSpace, Range.Indices);
        if (Range.Materials != VK_NULL_HANDLE)
        {
            vmaVirtualFree(MaterialSpace, Range.Materials);
        }
        return Result.GetError();
    }
    return Range;
}

TResult<TUniquePtr<FMeshPage>> MVulkanDevice::CreateMeshPage(uint64 VertexCount, uint64 IndexCount)
{
    // 12 MB of positions, 36 MB of the rest of the vertices and 16 MB of indices, or more for a mesh that needs it
    static constexpr uint64 PageVertices = 1024 * 1024;
    static constexpr uint64 PageIndices = 4 * 1024 * 1024;
    const uint64 Vertices = FMath::Max(PageVertices, VertexCount);
    const uint64 Indices = FMath::Max(PageIndices, IndexCount);
    TUniquePtr<FMeshPage> Page = MakeUnique<FMeshPage>();
    TResult<TUniquePtr<FVulkanBuffer>> Positions = CreateBuffer(Vertices * sizeof(FVector), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false, "Mesh page positions");
    TResult<TUniquePtr<FVulkanBuffer>> Attributes = CreateBuffer(Vertices * sizeof(FMeshAttributes), VK_BUFFER_USAGE_VERTEX_BUFFER_BIT, false, "Mesh page attributes");
    TResult<TUniquePtr<FVulkanBuffer>> PageIndexBuffer = CreateBuffer(Indices * sizeof(uint32), VK_BUFFER_USAGE_INDEX_BUFFER_BIT, false, "Mesh page indices");
    if (Positions.IsError() || Attributes.IsError() || PageIndexBuffer.IsError())
    {
        ReleaseLater(Positions.IsOk() ? Positions.StealValue() : TUniquePtr<FVulkanBuffer>());
        ReleaseLater(Attributes.IsOk() ? Attributes.StealValue() : TUniquePtr<FVulkanBuffer>());
        ReleaseLater(PageIndexBuffer.IsOk() ? PageIndexBuffer.StealValue() : TUniquePtr<FVulkanBuffer>());
        return MakeError("Cannot create a mesh page of {} vertices.", Vertices);
    }
    Page->Positions = Positions.StealValue();
    Page->Attributes = Attributes.StealValue();
    Page->Indices = PageIndexBuffer.StealValue();
    const VmaVirtualBlockCreateInfo VertexSpace{.size = Vertices};
    const VmaVirtualBlockCreateInfo IndexSpace{.size = Indices};
    if (vmaCreateVirtualBlock(&VertexSpace, &Page->VertexSpace) != VK_SUCCESS || vmaCreateVirtualBlock(&IndexSpace, &Page->IndexSpace) != VK_SUCCESS)
    {
        if (Page->VertexSpace != VK_NULL_HANDLE)
        {
            vmaDestroyVirtualBlock(Page->VertexSpace);
        }
        ReleaseLater(MoveTemp(Page->Positions));
        ReleaseLater(MoveTemp(Page->Attributes));
        ReleaseLater(MoveTemp(Page->Indices));
        return MakeError("Cannot create a mesh page's records.");
    }
    return Page;
}

uint64 MVulkanDevice::GetMaterialBytes() const
{
    VmaStatistics Statistics{};
    vmaGetVirtualBlockStatistics(MaterialSpace, &Statistics);
    return Statistics.allocationBytes * sizeof(FGpuMaterial);
}

void MVulkanDevice::ReleaseLater(const FMeshRange& Range)
{
    if (Range.Page >= 0 || Range.Materials != VK_NULL_HANDLE)
    {
        Released.Add(FReleased{.Frame = CurrentFrame, .Mesh = Range});
    }
}

void MVulkanDevice::ReleaseLater(TUniquePtr<FVulkanBuffer> Buffer)
{
    if (Buffer.IsValid())
    {
        ReleaseLater(Buffer->Buffer, Buffer->Allocation);
    }
}

void MVulkanDevice::ReleaseLater(VkBuffer Buffer, VmaAllocation Allocation)
{
    if (Buffer != VK_NULL_HANDLE)
    {
        Released.Add(FReleased{.Frame = CurrentFrame, .Buffer = Buffer, .BufferAllocation = Allocation});
    }
}

void MVulkanDevice::CollectGarbage(uint64 FinishedFrame)
{
    for (int32 Index = Released.Num() - 1; Index >= 0; --Index)
    {
        FReleased& Entry = Released[Index];
        if (Entry.Frame > FinishedFrame)
        {
            continue;
        }
        if (Entry.Image.IsValid())
        {
            DestroyImage(*Entry.Image);
        }
        if (Entry.Buffer != VK_NULL_HANDLE)
        {
            vmaDestroyBuffer(Allocator, Entry.Buffer, Entry.BufferAllocation);
        }
        if (Entry.Mesh.Page >= 0)
        {
            vmaVirtualFree(MeshPages[Entry.Mesh.Page]->VertexSpace, Entry.Mesh.Vertices);
            vmaVirtualFree(MeshPages[Entry.Mesh.Page]->IndexSpace, Entry.Mesh.Indices);
        }
        if (Entry.Mesh.Materials != VK_NULL_HANDLE)
        {
            vmaVirtualFree(MaterialSpace, Entry.Mesh.Materials);
        }
        Released.RemoveAt(Index);
    }
}

void MVulkanDevice::AddTexture(FVulkanImage& Image)
{
    if (!FreeTextureIndices.IsEmpty())
    {
        Image.TextureIndex = FreeTextureIndices.Pop();
    }
    else if (NextTextureIndex < MaxTextures)
    {
        Image.TextureIndex = NextTextureIndex++;
    }
    else
    {
        FLog::Error(LogVulkan, "More than {} textures are loaded; the newest draws as white.", MaxTextures);
        Image.TextureIndex = 0;
        return;
    }
    // A depth map goes only where it is read compared
    const bool bDepth = IsDepthFormat(Image.Format);
    const VkDescriptorImageInfo ImageInfos[] = {
        {.sampler = bDepth ? ShadowSampler : Sampler, .imageView = Image.View, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
        {.sampler = RepeatSampler, .imageView = Image.View, .imageLayout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL},
    };
    const VkWriteDescriptorSet Writes[] = {
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = TextureSet, .dstBinding = bDepth ? 2u : 0u, .dstArrayElement = Image.TextureIndex, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &ImageInfos[0]},
        {.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET, .dstSet = TextureSet, .dstBinding = 1, .dstArrayElement = Image.TextureIndex, .descriptorCount = 1, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .pImageInfo = &ImageInfos[1]},
    };
    vkUpdateDescriptorSets(Device, bDepth ? 1u : 2u, Writes, 0, nullptr);
}

void MVulkanDevice::TransitionImage(VkCommandBuffer Commands, VkImage Image, VkImageLayout Old, VkImageLayout New, VkImageAspectFlags Aspect)
{
    // Everything before finishes before anything after starts: simple, and enough for a few passes a frame
    const VkImageMemoryBarrier2 Barrier{
        .sType = VK_STRUCTURE_TYPE_IMAGE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
        .oldLayout = Old,
        .newLayout = New,
        .srcQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .dstQueueFamilyIndex = VK_QUEUE_FAMILY_IGNORED,
        .image = Image,
        .subresourceRange = {Aspect, 0, VK_REMAINING_MIP_LEVELS, 0, 1},
    };
    const VkDependencyInfo Dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .imageMemoryBarrierCount = 1, .pImageMemoryBarriers = &Barrier};
    vkCmdPipelineBarrier2(Commands, &Dependency);
}

bool MVulkanDevice::IsDepthFormat(VkFormat Format)
{
    return Format == VK_FORMAT_D32_SFLOAT || Format == VK_FORMAT_D16_UNORM || Format == VK_FORMAT_D24_UNORM_S8_UINT || Format == VK_FORMAT_D32_SFLOAT_S8_UINT;
}

void MVulkanDevice::SetName(VkObjectType Type, uint64 Handle, FStringView Label) const
{
    if (!bDebugUtils)
    {
        return;
    }
    const FString Text(Label);
    const VkDebugUtilsObjectNameInfoEXT Info{.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_OBJECT_NAME_INFO_EXT, .objectType = Type, .objectHandle = Handle, .pObjectName = Text.GetCStr()};
    vkSetDebugUtilsObjectNameEXT(Device, &Info);
}

void MVulkanDevice::BeginLabel(VkCommandBuffer Commands, const char* Label) const
{
    if (bDebugUtils)
    {
        const VkDebugUtilsLabelEXT Info{.sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_LABEL_EXT, .pLabelName = Label};
        vkCmdBeginDebugUtilsLabelEXT(Commands, &Info);
    }
}

void MVulkanDevice::EndLabel(VkCommandBuffer Commands) const
{
    if (bDebugUtils)
    {
        vkCmdEndDebugUtilsLabelEXT(Commands);
    }
}

TResult<void> MVulkanDevice::SubmitNow(const TFunction<void(VkCommandBuffer)>& Record)
{
    const VkCommandBufferAllocateInfo AllocateInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_ALLOCATE_INFO, .commandPool = ImmediatePool, .level = VK_COMMAND_BUFFER_LEVEL_PRIMARY, .commandBufferCount = 1};
    VkCommandBuffer Commands = VK_NULL_HANDLE;
    if (vkAllocateCommandBuffers(Device, &AllocateInfo, &Commands) != VK_SUCCESS)
    {
        return MakeError("Cannot allocate a Vulkan command buffer.");
    }
    const VkCommandBufferBeginInfo BeginInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_BEGIN_INFO, .flags = VK_COMMAND_BUFFER_USAGE_ONE_TIME_SUBMIT_BIT};
    vkBeginCommandBuffer(Commands, &BeginInfo);
    Record(Commands);

    // What the work wrote is seen by every later use of it on the GPU
    const VkMemoryBarrier2 Written{
        .sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2,
        .srcStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .srcAccessMask = VK_ACCESS_2_MEMORY_WRITE_BIT,
        .dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT,
        .dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT,
    };
    const VkDependencyInfo Dependency{.sType = VK_STRUCTURE_TYPE_DEPENDENCY_INFO, .memoryBarrierCount = 1, .pMemoryBarriers = &Written};
    vkCmdPipelineBarrier2(Commands, &Dependency);
    vkEndCommandBuffer(Commands);

    const VkFenceCreateInfo FenceInfo{.sType = VK_STRUCTURE_TYPE_FENCE_CREATE_INFO};
    VkFence Fence = VK_NULL_HANDLE;
    vkCreateFence(Device, &FenceInfo, nullptr, &Fence);
    const VkCommandBufferSubmitInfo CommandInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_BUFFER_SUBMIT_INFO, .commandBuffer = Commands};
    const VkSubmitInfo2 SubmitInfo{.sType = VK_STRUCTURE_TYPE_SUBMIT_INFO_2, .commandBufferInfoCount = 1, .pCommandBufferInfos = &CommandInfo};
    const VkResult Submitted = vkQueueSubmit2(Queue, 1, &SubmitInfo, Fence);
    if (Submitted == VK_SUCCESS)
    {
        vkWaitForFences(Device, 1, &Fence, VK_TRUE, UINT64_MAX);
    }
    vkDestroyFence(Device, Fence, nullptr);
    vkFreeCommandBuffers(Device, ImmediatePool, 1, &Commands);
    if (Submitted != VK_SUCCESS)
    {
        return MakeError("Cannot submit GPU work: Vulkan error {}.", static_cast<int32>(Submitted));
    }
    return {};
}

TResult<void> MVulkanDevice::CreateInstance(SDL_Window* Window, bool bValidation)
{
    TArray<const char*> Extensions;
    if (Window != nullptr)
    {
        Uint32 Count = 0;
        const char* const* Needed = SDL_Vulkan_GetInstanceExtensions(&Count);
        if (Needed == nullptr)
        {
            return MakeError("Cannot show Vulkan in the window: {}.", SDL_GetError());
        }
        for (Uint32 Index = 0; Index < Count; ++Index)
        {
            Extensions.Add(Needed[Index]);
        }
    }

    uint32 AvailableCount = 0;
    vkEnumerateInstanceExtensionProperties(nullptr, &AvailableCount, nullptr);
    TArray<VkExtensionProperties> Available;
    Available.SetNum(static_cast<int32>(AvailableCount));
    vkEnumerateInstanceExtensionProperties(nullptr, &AvailableCount, Available.GetData());
    for (const VkExtensionProperties& Extension : Available)
    {
        if (FStringView(Extension.extensionName) == VK_EXT_DEBUG_UTILS_EXTENSION_NAME)
        {
            bDebugUtils = true;
            Extensions.Add(VK_EXT_DEBUG_UTILS_EXTENSION_NAME);
        }
    }

    TArray<const char*> Layers;
    if (bValidation)
    {
        uint32 LayerCount = 0;
        vkEnumerateInstanceLayerProperties(&LayerCount, nullptr);
        TArray<VkLayerProperties> LayerList;
        LayerList.SetNum(static_cast<int32>(LayerCount));
        vkEnumerateInstanceLayerProperties(&LayerCount, LayerList.GetData());
        if (LayerList.ContainsByPredicate([](const VkLayerProperties& Layer)
                { return FStringView(Layer.layerName) == ValidationLayer; }))
        {
            Layers.Add(ValidationLayer);
        }
        else
        {
            FLog::Info(LogVulkan, "The Vulkan validation layer is not installed, so Vulkan calls are not checked.");
        }
    }

    const VkApplicationInfo ApplicationInfo{.sType = VK_STRUCTURE_TYPE_APPLICATION_INFO, .pEngineName = "moon", .apiVersion = VK_API_VERSION_1_3};
    const VkInstanceCreateInfo InstanceInfo{
        .sType = VK_STRUCTURE_TYPE_INSTANCE_CREATE_INFO,
        .pApplicationInfo = &ApplicationInfo,
        .enabledLayerCount = static_cast<uint32>(Layers.Num()),
        .ppEnabledLayerNames = Layers.GetData(),
        .enabledExtensionCount = static_cast<uint32>(Extensions.Num()),
        .ppEnabledExtensionNames = Extensions.GetData(),
    };
    if (const VkResult Result = vkCreateInstance(&InstanceInfo, nullptr, &Instance); Result != VK_SUCCESS)
    {
        return MakeError("Cannot start Vulkan 1.3: Vulkan error {}.", static_cast<int32>(Result));
    }
    volkLoadInstanceOnly(Instance);

    if (bDebugUtils && !Layers.IsEmpty())
    {
        const VkDebugUtilsMessengerCreateInfoEXT MessengerInfo{
            .sType = VK_STRUCTURE_TYPE_DEBUG_UTILS_MESSENGER_CREATE_INFO_EXT,
            .messageSeverity = VK_DEBUG_UTILS_MESSAGE_SEVERITY_WARNING_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT,
            .messageType = VK_DEBUG_UTILS_MESSAGE_TYPE_GENERAL_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_VALIDATION_BIT_EXT | VK_DEBUG_UTILS_MESSAGE_TYPE_PERFORMANCE_BIT_EXT,
            .pfnUserCallback = &MVulkanDevice::OnValidationMessage,
        };
        vkCreateDebugUtilsMessengerEXT(Instance, &MessengerInfo, nullptr, &Messenger);
    }
    return {};
}

TResult<void> MVulkanDevice::PickPhysicalDevice()
{
    uint32 Count = 0;
    vkEnumeratePhysicalDevices(Instance, &Count, nullptr);
    TArray<VkPhysicalDevice> Candidates;
    Candidates.SetNum(static_cast<int32>(Count));
    vkEnumeratePhysicalDevices(Instance, &Count, Candidates.GetData());

    int32 BestScore = -1;
    for (const VkPhysicalDevice Candidate : Candidates)
    {
        VkPhysicalDeviceProperties Properties{};
        vkGetPhysicalDeviceProperties(Candidate, &Properties);
        if (Properties.apiVersion < VK_API_VERSION_1_3)
        {
            continue;
        }
        VkPhysicalDeviceVulkan12Features Features12{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES};
        VkPhysicalDeviceVulkan13Features Features13{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &Features12};
        VkPhysicalDeviceFeatures2 Features{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &Features13};
        vkGetPhysicalDeviceFeatures2(Candidate, &Features);
        if (!Features13.dynamicRendering || !Features13.synchronization2 || !Features12.runtimeDescriptorArray || !Features12.descriptorBindingPartiallyBound || !Features12.shaderSampledImageArrayNonUniformIndexing || !Features12.descriptorBindingSampledImageUpdateAfterBind || !Features12.descriptorBindingUpdateUnusedWhilePending || !Features12.bufferDeviceAddress || !Features.features.shaderInt64 || !Features.features.multiDrawIndirect || !Features12.drawIndirectCount || !Features.features.drawIndirectFirstInstance || !Features.features.samplerAnisotropy || !Features.features.fillModeNonSolid || !Features.features.textureCompressionBC)
        {
            continue;
        }

        // A queue that draws, and shows in the window when there is one
        uint32 FamilyCount = 0;
        vkGetPhysicalDeviceQueueFamilyProperties(Candidate, &FamilyCount, nullptr);
        TArray<VkQueueFamilyProperties> Families;
        Families.SetNum(static_cast<int32>(FamilyCount));
        vkGetPhysicalDeviceQueueFamilyProperties(Candidate, &FamilyCount, Families.GetData());
        int32 Family = IndexNone;
        for (int32 Index = 0; Index < Families.Num() && Family == IndexNone; ++Index)
        {
            VkBool32 bPresents = VK_TRUE;
            if (Surface != VK_NULL_HANDLE)
            {
                vkGetPhysicalDeviceSurfaceSupportKHR(Candidate, static_cast<uint32>(Index), Surface, &bPresents);
            }
            if ((Families[Index].queueFlags & VK_QUEUE_GRAPHICS_BIT) != 0 && bPresents)
            {
                Family = Index;
            }
        }
        if (Family == IndexNone)
        {
            continue;
        }

        const int32 Score = Properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_DISCRETE_GPU ? 2 : (Properties.deviceType == VK_PHYSICAL_DEVICE_TYPE_INTEGRATED_GPU ? 1 : 0);
        if (Score > BestScore)
        {
            BestScore = Score;
            PhysicalDevice = Candidate;
            QueueFamily = static_cast<uint32>(Family);
            Name = Properties.deviceName;
            TimestampPeriod = Properties.limits.timestampPeriod;
            MaxImageSize = Properties.limits.maxImageDimension2D;
            MaxAnisotropy = Properties.limits.maxSamplerAnisotropy;
            bTimestamps = Families[Family].timestampValidBits > 0;
        }
    }
    if (PhysicalDevice == VK_NULL_HANDLE)
    {
        return MakeError("No GPU here can run Vulkan 1.3 with dynamic rendering, bindless textures, anisotropic filtering and BC texture compression{}. Update the graphics driver.", Surface != VK_NULL_HANDLE ? " and show in the window" : "");
    }
    return {};
}

TResult<void> MVulkanDevice::CreateDevice()
{
    uint32 Count = 0;
    vkEnumerateDeviceExtensionProperties(PhysicalDevice, nullptr, &Count, nullptr);
    TArray<VkExtensionProperties> Available;
    Available.SetNum(static_cast<int32>(Count));
    vkEnumerateDeviceExtensionProperties(PhysicalDevice, nullptr, &Count, Available.GetData());
    const auto Has = [&Available](const char* Extension)
    {
        return Available.ContainsByPredicate([Extension](const VkExtensionProperties& Candidate)
            { return FStringView(Candidate.extensionName) == Extension; });
    };

    TArray<const char*> Extensions;
    if (Surface != VK_NULL_HANDLE)
    {
        Extensions.Add(VK_KHR_SWAPCHAIN_EXTENSION_NAME);
    }
    // Matching GPU times to the CPU's needs the GPU clock and the CPU clock read together
    bCalibratedTimestamps = bTimestamps && Has(VK_KHR_CALIBRATED_TIMESTAMPS_EXTENSION_NAME);
    if (bCalibratedTimestamps)
    {
        Extensions.Add(VK_KHR_CALIBRATED_TIMESTAMPS_EXTENSION_NAME);
    }

    VkPhysicalDeviceVulkan12Features Features12{
        .sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_2_FEATURES,
        .drawIndirectCount = VK_TRUE,
        .descriptorIndexing = VK_TRUE,
        .shaderSampledImageArrayNonUniformIndexing = VK_TRUE,
        .descriptorBindingSampledImageUpdateAfterBind = VK_TRUE,
        .descriptorBindingUpdateUnusedWhilePending = VK_TRUE,
        .descriptorBindingPartiallyBound = VK_TRUE,
        .runtimeDescriptorArray = VK_TRUE,
        .bufferDeviceAddress = VK_TRUE,
    };
    VkPhysicalDeviceVulkan13Features Features13{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_VULKAN_1_3_FEATURES, .pNext = &Features12, .synchronization2 = VK_TRUE, .dynamicRendering = VK_TRUE};
    const float Priority = 1.0f;
    const VkDeviceQueueCreateInfo QueueInfo{.sType = VK_STRUCTURE_TYPE_DEVICE_QUEUE_CREATE_INFO, .queueFamilyIndex = QueueFamily, .queueCount = 1, .pQueuePriorities = &Priority};
    const VkPhysicalDeviceFeatures2 Features{.sType = VK_STRUCTURE_TYPE_PHYSICAL_DEVICE_FEATURES_2, .pNext = &Features13, .features = {.multiDrawIndirect = VK_TRUE, .drawIndirectFirstInstance = VK_TRUE, .fillModeNonSolid = VK_TRUE, .samplerAnisotropy = VK_TRUE, .textureCompressionBC = VK_TRUE, .shaderInt64 = VK_TRUE}};
    const VkDeviceCreateInfo DeviceInfo{
        .sType = VK_STRUCTURE_TYPE_DEVICE_CREATE_INFO,
        .pNext = &Features,
        .queueCreateInfoCount = 1,
        .pQueueCreateInfos = &QueueInfo,
        .enabledExtensionCount = static_cast<uint32>(Extensions.Num()),
        .ppEnabledExtensionNames = Extensions.GetData(),
    };
    if (const VkResult Result = vkCreateDevice(PhysicalDevice, &DeviceInfo, nullptr, &Device); Result != VK_SUCCESS)
    {
        return MakeError("Cannot open the GPU {}: Vulkan error {}.", Name, static_cast<int32>(Result));
    }
    volkLoadDevice(Device);
    vkGetDeviceQueue(Device, QueueFamily, 0, &Queue);

    const VmaVulkanFunctions Functions{.vkGetInstanceProcAddr = vkGetInstanceProcAddr, .vkGetDeviceProcAddr = vkGetDeviceProcAddr};
    const VmaAllocatorCreateInfo AllocatorInfo{
        .flags = VMA_ALLOCATOR_CREATE_BUFFER_DEVICE_ADDRESS_BIT,
        .physicalDevice = PhysicalDevice,
        .device = Device,
        .pVulkanFunctions = &Functions,
        .instance = Instance,
        .vulkanApiVersion = VK_API_VERSION_1_3,
    };
    if (vmaCreateAllocator(&AllocatorInfo, &Allocator) != VK_SUCCESS)
    {
        return MakeError("Cannot start the GPU memory allocator.");
    }
    return {};
}

TResult<void> MVulkanDevice::CreateSharedObjects()
{
    const VkSamplerCreateInfo SamplerInfo{
        .sType = VK_STRUCTURE_TYPE_SAMPLER_CREATE_INFO,
        .magFilter = VK_FILTER_LINEAR,
        .minFilter = VK_FILTER_LINEAR,
        .mipmapMode = VK_SAMPLER_MIPMAP_MODE_LINEAR,
        .addressModeU = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeV = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .addressModeW = VK_SAMPLER_ADDRESS_MODE_CLAMP_TO_EDGE,
        .anisotropyEnable = VK_TRUE,
        .maxAnisotropy = FMath::Min(MostAnisotropy, MaxAnisotropy),
        .maxLod = VK_LOD_CLAMP_NONE,
    };
    VkSamplerCreateInfo RepeatInfo = SamplerInfo;
    RepeatInfo.addressModeU = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    RepeatInfo.addressModeV = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    RepeatInfo.addressModeW = VK_SAMPLER_ADDRESS_MODE_REPEAT;
    // Depth maps are read compared with a depth, filtered between the four nearest texels; depth is reversed, so a texel nearer than the depth gives 0
    VkSamplerCreateInfo ShadowInfo = SamplerInfo;
    ShadowInfo.mipmapMode = VK_SAMPLER_MIPMAP_MODE_NEAREST;
    ShadowInfo.anisotropyEnable = VK_FALSE;
    ShadowInfo.maxAnisotropy = 1.0f;
    ShadowInfo.compareEnable = VK_TRUE;
    ShadowInfo.compareOp = VK_COMPARE_OP_GREATER_OR_EQUAL;
    if (vkCreateSampler(Device, &SamplerInfo, nullptr, &Sampler) != VK_SUCCESS || vkCreateSampler(Device, &RepeatInfo, nullptr, &RepeatSampler) != VK_SUCCESS || vkCreateSampler(Device, &ShadowInfo, nullptr, &ShadowSampler) != VK_SUCCESS)
    {
        return MakeError("Cannot create the texture samplers.");
    }

    // One array of every texture, filled as textures load, also while the GPU draws with it; places not filled yet are never read.
    // Binding 0 reads them clamped at the edges, binding 1 repeated, binding 2 holds only depth maps, read compared
    static constexpr VkDescriptorBindingFlags Flags = VK_DESCRIPTOR_BINDING_PARTIALLY_BOUND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_AFTER_BIND_BIT | VK_DESCRIPTOR_BINDING_UPDATE_UNUSED_WHILE_PENDING_BIT;
    const VkDescriptorBindingFlags BindingFlags[] = {Flags, Flags, Flags};
    const VkDescriptorSetLayoutBindingFlagsCreateInfo FlagsInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_BINDING_FLAGS_CREATE_INFO, .bindingCount = 3, .pBindingFlags = BindingFlags};
    const VkDescriptorSetLayoutBinding Bindings[] = {
        {.binding = 0, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = MaxTextures, .stageFlags = VK_SHADER_STAGE_ALL},
        {.binding = 1, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = MaxTextures, .stageFlags = VK_SHADER_STAGE_ALL},
        {.binding = 2, .descriptorType = VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, .descriptorCount = MaxTextures, .stageFlags = VK_SHADER_STAGE_ALL},
    };
    const VkDescriptorSetLayoutCreateInfo LayoutInfo{
        .sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_LAYOUT_CREATE_INFO,
        .pNext = &FlagsInfo,
        .flags = VK_DESCRIPTOR_SET_LAYOUT_CREATE_UPDATE_AFTER_BIND_POOL_BIT,
        .bindingCount = 3,
        .pBindings = Bindings,
    };
    if (vkCreateDescriptorSetLayout(Device, &LayoutInfo, nullptr, &TextureLayout) != VK_SUCCESS)
    {
        return MakeError("Cannot create the texture array's layout.");
    }
    const VkDescriptorPoolSize PoolSize{VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER, MaxTextures * 3};
    const VkDescriptorPoolCreateInfo PoolInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_POOL_CREATE_INFO, .flags = VK_DESCRIPTOR_POOL_CREATE_UPDATE_AFTER_BIND_BIT, .maxSets = 1, .poolSizeCount = 1, .pPoolSizes = &PoolSize};
    if (vkCreateDescriptorPool(Device, &PoolInfo, nullptr, &TexturePool) != VK_SUCCESS)
    {
        return MakeError("Cannot create the texture array's pool.");
    }
    const VkDescriptorSetAllocateInfo SetInfo{.sType = VK_STRUCTURE_TYPE_DESCRIPTOR_SET_ALLOCATE_INFO, .descriptorPool = TexturePool, .descriptorSetCount = 1, .pSetLayouts = &TextureLayout};
    if (vkAllocateDescriptorSets(Device, &SetInfo, &TextureSet) != VK_SUCCESS)
    {
        return MakeError("Cannot create the texture array.");
    }

    const VkCommandPoolCreateInfo CommandPoolInfo{.sType = VK_STRUCTURE_TYPE_COMMAND_POOL_CREATE_INFO, .flags = VK_COMMAND_POOL_CREATE_TRANSIENT_BIT, .queueFamilyIndex = QueueFamily};
    if (vkCreateCommandPool(Device, &CommandPoolInfo, nullptr, &ImmediatePool) != VK_SUCCESS)
    {
        return MakeError("Cannot create a Vulkan command pool.");
    }

    // One fixed buffer of materials, its slots handed out in runs as meshes are placed
    TResult<TUniquePtr<FVulkanBuffer>> Materials = CreateBuffer(static_cast<VkDeviceSize>(MaxMaterials) * sizeof(FGpuMaterial), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, false, "Materials");
    if (Materials.IsError())
    {
        return Materials.GetError();
    }
    MaterialBuffer = Materials.StealValue();
    const VmaVirtualBlockCreateInfo MaterialSlots{.size = MaxMaterials};
    if (vmaCreateVirtualBlock(&MaterialSlots, &MaterialSpace) != VK_SUCCESS)
    {
        return MakeError("Cannot create the material buffer's records.");
    }
    return {};
}

void MVulkanDevice::DestroyImage(FVulkanImage& Image)
{
    if (Image.UIDescriptor != VK_NULL_HANDLE && ImGui::GetCurrentContext() != nullptr && ImGui::GetIO().BackendRendererUserData != nullptr)
    {
        ImGui_ImplVulkan_RemoveTexture(Image.UIDescriptor);
    }
    if (Image.TextureIndex != 0)
    {
        FreeTextureIndices.Add(Image.TextureIndex);
    }
    ResidentTextures.Remove(Image.Serial);
    vkDestroyImageView(Device, Image.View, nullptr);
    vmaDestroyImage(Allocator, Image.Image, Image.Allocation);
    Image = FVulkanImage();
}

VKAPI_ATTR VkBool32 VKAPI_CALL MVulkanDevice::OnValidationMessage(VkDebugUtilsMessageSeverityFlagBitsEXT Severity, VkDebugUtilsMessageTypeFlagsEXT, const VkDebugUtilsMessengerCallbackDataEXT* Data, void*)
{
    if (Severity >= VK_DEBUG_UTILS_MESSAGE_SEVERITY_ERROR_BIT_EXT)
    {
        FLog::Error(LogVulkan, "{}", Data->pMessage);
    }
    else
    {
        FLog::Warning(LogVulkan, "{}", Data->pMessage);
    }
    return VK_FALSE;
}

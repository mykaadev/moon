#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "Assets/Images/Types/FImage.h"

#include <imgui.h>
#include <imgui_impl_vulkan.h>

#include <cstring>

static constexpr FLogCategory LogVulkanMemory = FLogCategory("Vulkan");

TResult<TUniquePtr<FVulkanImage>> MVulkanDevice::CreateImage(
    uint32 Width, uint32 Height, VkFormat Format, VkImageUsageFlags Usage, FStringView Label, uint32 MipLevels)
{
    TUniquePtr<FVulkanImage> Image = MakeUnique<FVulkanImage>();
    Image->Format = Format;
    Image->Extent = VkExtent2D(LMathLibrary::Max(Width, 1u), LMathLibrary::Max(Height, 1u));
    Image->Serial = NextImageSerial++;
    Image->MipLevels = LMathLibrary::Max(MipLevels, 1u);
    VkImageCreateInfo ImageInfo;
    ImageInfo.sType = VK_STRUCTURE_TYPE_IMAGE_CREATE_INFO;
    ImageInfo.imageType = VK_IMAGE_TYPE_2D;
    ImageInfo.format = Format;
    ImageInfo.extent = VkExtent3D(Image->Extent.width, Image->Extent.height, 1);
    ImageInfo.mipLevels = Image->MipLevels;
    ImageInfo.arrayLayers = 1;
    ImageInfo.samples = VK_SAMPLE_COUNT_1_BIT;
    ImageInfo.tiling = VK_IMAGE_TILING_OPTIMAL;
    ImageInfo.usage = Usage;
    ImageInfo.sharingMode = VK_SHARING_MODE_EXCLUSIVE;
    ImageInfo.initialLayout = VK_IMAGE_LAYOUT_UNDEFINED;
    VmaAllocationCreateInfo MemoryInfo;
    MemoryInfo.usage = VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE;
    if (vmaCreateImage(Allocator, &ImageInfo, &MemoryInfo, &Image->Image, &Image->Allocation, nullptr) != VK_SUCCESS)
    {
        return MakeError("Cannot create a {}x{} GPU image for '{}'.", Width, Height, Label);
    }
    VkImageViewCreateInfo ViewInfo;
    ViewInfo.sType = VK_STRUCTURE_TYPE_IMAGE_VIEW_CREATE_INFO;
    ViewInfo.image = Image->Image;
    ViewInfo.viewType = VK_IMAGE_VIEW_TYPE_2D;
    ViewInfo.format = Format;
    ViewInfo.subresourceRange.aspectMask = GetAspect(Format);
    ViewInfo.subresourceRange.levelCount = VK_REMAINING_MIP_LEVELS;
    ViewInfo.subresourceRange.layerCount = 1;
    if (vkCreateImageView(Device, &ViewInfo, nullptr, &Image->View) != VK_SUCCESS)
    {
        DestroyImage(*Image);
        return MakeError("Cannot create the view of the GPU image for '{}'.", Label);
    }
    SetName(VK_OBJECT_TYPE_IMAGE, reinterpret_cast<uint64>(Image->Image), Label);
    return Image;
}

TUniquePtr<FVulkanImage> MVulkanDevice::MakeTarget(
    VkExtent2D Size, VkFormat Format, FStringView Label, VkImageUsageFlags MoreUsage)
{
    const VkImageUsageFlags Drawn =
        IsDepthFormat(Format) ? VK_IMAGE_USAGE_DEPTH_STENCIL_ATTACHMENT_BIT : VK_IMAGE_USAGE_COLOR_ATTACHMENT_BIT;
    TResult<TUniquePtr<FVulkanImage>> Created =
        CreateImage(Size.width, Size.height, Format, Drawn | VK_IMAGE_USAGE_SAMPLED_BIT | MoreUsage, Label);
    ENGINE_CHECKF(Created.IsOk(), "{}", Created.GetError().Message);
    TUniquePtr<FVulkanImage> Target = Created.StealValue();
    AddTexture(*Target);
    return Target;
}

uint64 MVulkanDevice::GetImageBytes(const FVulkanImage& Image) const
{
    VmaAllocationInfo Allocation;
    vmaGetAllocationInfo(Allocator, Image.Allocation, &Allocation);
    return Allocation.size;
}

VkFormat MVulkanDevice::GetTextureFormat(EImageFormat Format, bool bSrgb)
{
    if (Format == EImageFormat::Bc7)
    {
        return bSrgb ? VK_FORMAT_BC7_SRGB_BLOCK : VK_FORMAT_BC7_UNORM_BLOCK;
    }
    return bSrgb ? VK_FORMAT_R8G8B8A8_SRGB : VK_FORMAT_R8G8B8A8_UNORM;
}

TResult<TUniquePtr<FVulkanBuffer>> MVulkanDevice::CreateBuffer(
    VkDeviceSize Bytes, VkBufferUsageFlags Usage, bool bMapped, FStringView Label)
{
    const VkBufferUsageFlags Filled = bMapped ? 0u : static_cast<VkBufferUsageFlags>(VK_BUFFER_USAGE_TRANSFER_DST_BIT);
    const VmaAllocationCreateFlags Mapped =
        VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT;
    return CreateBufferWith(Bytes, Usage | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | Filled, bMapped ? Mapped : 0u,
        bMapped ? VMA_MEMORY_USAGE_AUTO : VMA_MEMORY_USAGE_AUTO_PREFER_DEVICE, Label);
}

TResult<TUniquePtr<FVulkanBuffer>> MVulkanDevice::CreateReadBackBuffer(VkDeviceSize Bytes, FStringView Label)
{
    static constexpr VkBufferUsageFlags Usage = VK_BUFFER_USAGE_STORAGE_BUFFER_BIT
        | VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT | VK_BUFFER_USAGE_TRANSFER_DST_BIT;
    return CreateBufferWith(Bytes, Usage,
        VMA_ALLOCATION_CREATE_HOST_ACCESS_RANDOM_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT, VMA_MEMORY_USAGE_AUTO, Label);
}

TResult<TUniquePtr<FVulkanBuffer>> MVulkanDevice::CreateStagingBuffer(VkDeviceSize Bytes)
{
    return CreateBufferWith(Bytes, VK_BUFFER_USAGE_TRANSFER_SRC_BIT,
        VMA_ALLOCATION_CREATE_HOST_ACCESS_SEQUENTIAL_WRITE_BIT | VMA_ALLOCATION_CREATE_MAPPED_BIT,
        VMA_MEMORY_USAGE_AUTO, "Upload");
}

TResult<TUniquePtr<FVulkanBuffer>> MVulkanDevice::CreateBufferWith(VkDeviceSize Bytes, VkBufferUsageFlags Usage,
    VmaAllocationCreateFlags Flags, VmaMemoryUsage Memory, FStringView Label)
{
    TUniquePtr<FVulkanBuffer> Buffer = MakeUnique<FVulkanBuffer>();
    Buffer->Size = LMathLibrary::Max<VkDeviceSize>(Bytes, 16);
    VkBufferCreateInfo BufferInfo;
    BufferInfo.sType = VK_STRUCTURE_TYPE_BUFFER_CREATE_INFO;
    BufferInfo.size = Buffer->Size;
    BufferInfo.usage = Usage;
    VmaAllocationCreateInfo MemoryInfo;
    MemoryInfo.flags = Flags;
    MemoryInfo.usage = Memory;
    VmaAllocationInfo Allocation;
    if (vmaCreateBuffer(Allocator, &BufferInfo, &MemoryInfo, &Buffer->Buffer, &Buffer->Allocation, &Allocation)
        != VK_SUCCESS)
    {
        return MakeError("Cannot create a {} byte GPU buffer for '{}'.", Buffer->Size, Label);
    }
    Buffer->Mapped = Allocation.pMappedData;
    if ((Usage & VK_BUFFER_USAGE_SHADER_DEVICE_ADDRESS_BIT) != 0)
    {
        VkBufferDeviceAddressInfo AddressInfo;
        AddressInfo.sType = VK_STRUCTURE_TYPE_BUFFER_DEVICE_ADDRESS_INFO;
        AddressInfo.buffer = Buffer->Buffer;
        Buffer->Address = vkGetBufferDeviceAddress(Device, &AddressInfo);
    }
    SetName(VK_OBJECT_TYPE_BUFFER, reinterpret_cast<uint64>(Buffer->Buffer), Label);
    return Buffer;
}

bool MVulkanDevice::ReserveBuffer(TUniquePtr<FVulkanBuffer>& Buffer, VkDeviceSize Bytes, VkBufferUsageFlags Usage,
    bool bMapped, FStringView Label, float Growth)
{
    if (Buffer.IsValid() && Buffer->Size >= Bytes)
    {
        return false;
    }
    ReleaseLater(MoveTemp(Buffer));
    const VkDeviceSize Grown = static_cast<VkDeviceSize>(static_cast<double>(Bytes) * Growth);
    TResult<TUniquePtr<FVulkanBuffer>> Created =
        CreateBuffer(LMathLibrary::Max<VkDeviceSize>(Grown, 4096), Usage, bMapped, Label);
    ENGINE_CHECKF(Created.IsOk(), "{}", Created.GetError().Message);
    Buffer = Created.StealValue();
    return true;
}

uint64 MVulkanDevice::GetFreeMemory() const
{
    const VkPhysicalDeviceMemoryProperties* Memory = nullptr;
    vmaGetMemoryProperties(Allocator, &Memory);
    VmaBudget Budgets[VK_MAX_MEMORY_HEAPS];
    vmaGetHeapBudgets(Allocator, Budgets);
    uint64 Free = 0;
    for (uint32 Heap = 0; Heap < Memory->memoryHeapCount; ++Heap)
    {
        if ((Memory->memoryHeaps[Heap].flags & VK_MEMORY_HEAP_DEVICE_LOCAL_BIT) != 0 && Budgets[Heap].budget > Budgets[Heap].usage)
        {
            Free = LMathLibrary::Max<uint64>(Free, Budgets[Heap].budget - Budgets[Heap].usage);
        }
    }
    return Free;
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
    const FVulkanCopy Copy =
        FVulkanCopy(Buffer.Buffer, Offset, LMathLibrary::Min(Bytes, Buffer.Size - LMathLibrary::Min(Offset, Buffer.Size)));
    return Upload(Data, TArrayView<const FVulkanCopy>(&Copy, 1));
}

TResult<void> MVulkanDevice::Upload(TArrayView<const uint8> Data, TArrayView<const FVulkanCopy> Copies)
{
    if (Data.IsEmpty())
    {
        return {};
    }
    TResult<TUniquePtr<FVulkanBuffer>> Staging = CreateStagingBuffer(static_cast<VkDeviceSize>(Data.Num()));
    ENGINE_RETURN_IF_ERROR(Staging);
    FVulkanBuffer& Copied = *Staging.GetValue();
    std::memcpy(Copied.Mapped, Data.GetData(), Data.Num());
    FlushBuffer(Copied);
    const TResult<void> Result = SubmitNow(
        [&Copied, Copies](VkCommandBuffer Commands)
    {
        RecordRuns(Commands, Copied, Copies);
    });
    DestroyBuffer(Copied);
    return Result;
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
        LLogLibrary::Error(LogVulkanMemory, "More than {} textures are loaded; the newest draws as white.", MaxTextures);
        Image.TextureIndex = 0;
        return;
    }

    // A depth map goes only where it is read compared, whole numbers only where they are read as such
    const bool bDepth = IsDepthFormat(Image.Format);
    const bool bNumbers = IsNumberFormat(Image.Format);
    static constexpr VkImageLayout Layout = VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL;
    const VkDescriptorImageInfo ImageInfos[] = {
        VkDescriptorImageInfo(bDepth ? ShadowSampler : (Image.bSharpPixels ? SharpSampler : Sampler), Image.View, Layout),
        VkDescriptorImageInfo(Image.bSharpPixels ? SharpRepeatSampler : RepeatSampler, Image.View, Layout),
    };
    const uint32 Bindings[] = {bNumbers ? 3u : (bDepth ? 2u : 0u), 1u};
    VkWriteDescriptorSet Writes[2];
    for (int32 Index = 0; Index < 2; ++Index)
    {
        VkWriteDescriptorSet& Write = Writes[Index];
        Write.sType = VK_STRUCTURE_TYPE_WRITE_DESCRIPTOR_SET;
        Write.dstSet = TextureSet;
        Write.dstBinding = Bindings[Index];
        Write.dstArrayElement = Image.TextureIndex;
        Write.descriptorCount = 1;
        Write.descriptorType =
            bNumbers ? VK_DESCRIPTOR_TYPE_SAMPLED_IMAGE : VK_DESCRIPTOR_TYPE_COMBINED_IMAGE_SAMPLER;
        Write.pImageInfo = &ImageInfos[Index];
    }
    vkUpdateDescriptorSets(Device, bDepth || bNumbers ? 1u : 2u, Writes, 0, nullptr);
}

void MVulkanDevice::ReleaseLater(TUniquePtr<FVulkanImage> Image)
{
    if (Image.IsValid())
    {
        // A copy that still waits, as after a failed upload, would use the image after it is gone
        DropCopies(*Image);
        const TSharedPtr<FVulkanImage> Held(MoveTemp(Image));
        ReleaseLater([this, Held]
        {
            DestroyImage(*Held);
        });
    }
}

void MVulkanDevice::ReleaseLater(TUniquePtr<FVulkanBuffer> Buffer)
{
    if (Buffer.IsValid() && Buffer->Buffer != VK_NULL_HANDLE)
    {
        const TSharedPtr<FVulkanBuffer> Held(MoveTemp(Buffer));
        ReleaseLater([this, Held]
        {
            DestroyBuffer(*Held);
        });
    }
}

void MVulkanDevice::ReleaseLater(TFunction<void()> Release)
{
    FReleased Waiting;
    Waiting.Frame = CurrentFrame;
    Waiting.Release = MoveTemp(Release);
    Released.Add(MoveTemp(Waiting));
}

void MVulkanDevice::CollectGarbage(uint64 FinishedFrame)
{
    // Due releases leave the queue before they run, so one may queue another
    TArray<TFunction<void()>> Due;
    do
    {
        Due.Clear();
        for (int32 Index = Released.Num() - 1; Index >= 0; --Index)
        {
            if (Released[Index].Frame <= FinishedFrame)
            {
                Due.Add(MoveTemp(Released[Index].Release));
                Released.RemoveAt(Index);
            }
        }
        for (TFunction<void()>& Release : Due)
        {
            Release();
        }
    } while (!Due.IsEmpty());
}

void MVulkanDevice::DestroyBuffer(FVulkanBuffer& Buffer)
{
    vmaDestroyBuffer(Allocator, Buffer.Buffer, Buffer.Allocation);
    Buffer = FVulkanBuffer();
}

void MVulkanDevice::DestroyImage(FVulkanImage& Image)
{
    if (Image.UIDescriptor != VK_NULL_HANDLE && ImGui::GetCurrentContext() != nullptr
        && ImGui::GetIO().BackendRendererUserData != nullptr)
    {
        ImGui_ImplVulkan_RemoveTexture(Image.UIDescriptor);
    }
    if (Image.TextureIndex != 0)
    {
        FreeTextureIndices.Add(Image.TextureIndex);
    }
    vkDestroyImageView(Device, Image.View, nullptr);
    vmaDestroyImage(Allocator, Image.Image, Image.Allocation);
    Image = FVulkanImage();
}

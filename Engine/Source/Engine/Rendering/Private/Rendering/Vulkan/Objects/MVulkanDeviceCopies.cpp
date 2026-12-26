#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "Assets/Images/Types/FImage.h"
#include "Assets/Images/Types/FImageArea.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

#include <cstring>

// The most bytes that wait for a frame, such as while the window is minimized and draws none
static constexpr VkDeviceSize MostWaitingBytes = 128 * 1024 * 1024;

TResult<void> MVulkanDevice::UploadLater(
    uint64 Owner, TArrayView<const uint8> Data, TArrayView<const FVulkanCopy> Copies)
{
    if (Data.IsEmpty())
    {
        return {};
    }
    const VkDeviceSize Bytes = static_cast<VkDeviceSize>(Data.Num());
    TResult<TUniquePtr<FVulkanBuffer>> Staging = CreateStagingBuffer(Bytes);
    ENGINE_RETURN_IF_ERROR(Staging);
    FBufferCopy Copy;
    Copy.Owner = Owner;
    Copy.Bytes = Staging.StealValue();
    Copy.Runs.Append(Copies.GetData(), Copies.Num());
    std::memcpy(Copy.Bytes->Mapped, Data.GetData(), Data.Num());
    FlushBuffer(*Copy.Bytes);
    BufferCopies.Add(MoveTemp(Copy));
    return LimitCopies(Bytes);
}

TResult<void> MVulkanDevice::UploadImage(FVulkanImage& Image, const FImage& Source)
{
    // One region per size, each right after the last; block formats round up to whole blocks
    const VkDeviceSize Bytes = static_cast<VkDeviceSize>(Source.Pixels.Num());
    TArray<VkBufferImageCopy> Regions;
    VkDeviceSize Offset = 0;
    for (uint32 Level = 0; Level < Image.MipLevels && Level < 32; ++Level)
    {
        const uint32 Width = LMathLibrary::Max(Image.Extent.width >> Level, 1u);
        const uint32 Height = LMathLibrary::Max(Image.Extent.height >> Level, 1u);
        VkBufferImageCopy Region;
        Region.bufferOffset = Offset;
        Region.imageSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_COLOR_BIT, Level, 0, 1);
        Region.imageExtent = VkExtent3D(Width, Height, 1);
        Regions.Add(Region);
        Offset += static_cast<VkDeviceSize>(
            LImagesLibrary::GetByteCount(static_cast<int32>(Width), static_cast<int32>(Height), 1, Source.Format));
    }
    if (Offset != Bytes || Regions.Num() != static_cast<int32>(Image.MipLevels))
    {
        return MakeError("{} bytes of {} do not fill the {} sizes of a {}x{} image.", Bytes,
            LImagesLibrary::GetFormatName(Source.Format), Image.MipLevels, Image.Extent.width, Image.Extent.height);
    }

    TResult<TUniquePtr<FVulkanBuffer>> Staging = CreateStagingBuffer(Bytes);
    ENGINE_RETURN_IF_ERROR(Staging);
    FImageCopy Copy;
    Copy.Image = &Image;
    Copy.Pixels = Staging.StealValue();
    Copy.Regions = MoveTemp(Regions);
    std::memcpy(Copy.Pixels->Mapped, Source.Pixels.GetData(), Source.Pixels.Num());
    FlushBuffer(*Copy.Pixels);
    ImageCopies.Add(MoveTemp(Copy));
    return LimitCopies(Bytes);
}

TResult<void> MVulkanDevice::ChangeImage(FVulkanImage& Image, const FImage& Source, TArrayView<const FImageArea> Areas)
{
    VkDeviceSize Bytes = 0;
    for (const FImageArea& Area : Areas)
    {
        Bytes += static_cast<VkDeviceSize>(Area.GetPixelCount()) * 4;
    }
    if (Bytes == 0)
    {
        return {};
    }
    TResult<TUniquePtr<FVulkanBuffer>> Staging = CreateStagingBuffer(Bytes);
    ENGINE_RETURN_IF_ERROR(Staging);

    // The rows of each area in turn, side by side
    FImageCopy Copy;
    Copy.Image = &Image;
    Copy.Pixels = Staging.StealValue();
    uint8* Written = static_cast<uint8*>(Copy.Pixels->Mapped);
    VkDeviceSize Offset = 0;
    for (const FImageArea& Area : Areas)
    {
        VkBufferImageCopy Region;
        Region.bufferOffset = Offset;
        Region.imageSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_COLOR_BIT, 0, 0, 1);
        Region.imageOffset = VkOffset3D(Area.X, Area.Y, 0);
        Region.imageExtent = VkExtent3D(static_cast<uint32>(Area.Width), static_cast<uint32>(Area.Height), 1);
        Copy.Regions.Add(Region);
        const size_t RowBytes = static_cast<size_t>(Area.Width) * 4;
        for (int32 Row = Area.Y; Row < Area.Y + Area.Height; ++Row)
        {
            std::memcpy(Written + Offset, &Source.Pixels[(Row * Source.Width + Area.X) * 4], RowBytes);
            Offset += RowBytes;
        }
    }
    Copy.bMakeSmaller = Image.MipLevels > 1;
    FlushBuffer(*Copy.Pixels);
    ImageCopies.Add(MoveTemp(Copy));
    return LimitCopies(Bytes);
}

TResult<void> MVulkanDevice::LimitCopies(VkDeviceSize Added)
{
    WaitingBytes += Added;
    if (WaitingBytes <= MostWaitingBytes)
    {
        return {};
    }
    return SubmitNow([this](VkCommandBuffer Commands)
    {
        RecordCopies(Commands);
    });
}

void MVulkanDevice::RecordCopies(VkCommandBuffer Commands)
{
    for (FBufferCopy& Copy : BufferCopies)
    {
        RecordRuns(Commands, *Copy.Bytes, Copy.Runs);
        ReleaseLater(MoveTemp(Copy.Bytes));
    }
    if (!BufferCopies.IsEmpty())
    {
        // Each run goes where nothing drawn before lies, so only what comes after has to wait
        VkMemoryBarrier2 Written;
        Written.sType = VK_STRUCTURE_TYPE_MEMORY_BARRIER_2;
        Written.srcStageMask = VK_PIPELINE_STAGE_2_COPY_BIT;
        Written.srcAccessMask = VK_ACCESS_2_TRANSFER_WRITE_BIT;
        Written.dstStageMask = VK_PIPELINE_STAGE_2_ALL_COMMANDS_BIT;
        Written.dstAccessMask = VK_ACCESS_2_MEMORY_READ_BIT | VK_ACCESS_2_MEMORY_WRITE_BIT;
        LVulkanBarriersLibrary::Record(
            Commands, TArrayView<const VkMemoryBarrier2>(&Written, 1), TArrayView<const VkImageMemoryBarrier2>());
    }
    BufferCopies.Clear();
    for (FImageCopy& Copy : ImageCopies)
    {
        FVulkanImage& Image = *Copy.Image;
        LVulkanBarriersLibrary::Use(Commands, CurrentFrame, FGpuAccess(Image, EGpuUse::TransferWrite));
        vkCmdCopyBufferToImage(Commands, Copy.Pixels->Buffer, Image.Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
            static_cast<uint32>(Copy.Regions.Num()), Copy.Regions.GetData());
        if (Copy.bMakeSmaller)
        {
            RecordSmallerSizes(Commands, Image);
        }
        LVulkanBarriersLibrary::Use(Commands, CurrentFrame, FGpuAccess(Image, EGpuUse::ShaderRead));
        ReleaseLater(MoveTemp(Copy.Pixels));
    }
    ImageCopies.Clear();
    WaitingBytes = 0;
}

void MVulkanDevice::RecordRuns(VkCommandBuffer Commands, const FVulkanBuffer& From, TArrayView<const FVulkanCopy> Runs)
{
    VkDeviceSize Start = 0;
    for (const FVulkanCopy& Run : Runs)
    {
        if (Run.Size > 0)
        {
            const VkBufferCopy Region = VkBufferCopy(Start, Run.TargetOffset, Run.Size);
            vkCmdCopyBuffer(Commands, From.Buffer, Run.Target, 1, &Region);
        }
        Start += Run.Size;
    }
}

void MVulkanDevice::RecordSmallerSizes(VkCommandBuffer Commands, FVulkanImage& Image)
{
    const auto GetCorner = [&Image](uint32 Level)
    {
        return VkOffset3D(static_cast<int32>(LMathLibrary::Max(Image.Extent.width >> Level, 1u)),
            static_cast<int32>(LMathLibrary::Max(Image.Extent.height >> Level, 1u)), 1);
    };

    // Each size is written, then read to fill the next; the GPU averages sRGB colors in linear light
    for (uint32 Level = 0; Level < Image.MipLevels; ++Level)
    {
        LVulkanBarriersLibrary::UseLevel(Commands, Image.Image, Level, EGpuUse::TransferWrite, EGpuUse::TransferRead);
        if (Level + 1 == Image.MipLevels)
        {
            break;
        }
        VkImageBlit Region;
        Region.srcSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_COLOR_BIT, Level, 0, 1);
        Region.srcOffsets[1] = GetCorner(Level);
        Region.dstSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_COLOR_BIT, Level + 1, 0, 1);
        Region.dstOffsets[1] = GetCorner(Level + 1);
        vkCmdBlitImage(Commands, Image.Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, Image.Image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, 1, &Region, VK_FILTER_LINEAR);
    }
    Image.LastUse = EGpuUse::TransferRead;
}

void MVulkanDevice::DropCopies(uint64 Owner)
{
    for (int32 Index = BufferCopies.Num() - 1; Index >= 0; --Index)
    {
        if (BufferCopies[Index].Owner == Owner)
        {
            WaitingBytes -= LMathLibrary::Min(WaitingBytes, BufferCopies[Index].Bytes->Size);
            ReleaseLater(MoveTemp(BufferCopies[Index].Bytes));
            BufferCopies.RemoveAt(Index);
        }
    }
}

void MVulkanDevice::DropCopies(const FVulkanImage& Image)
{
    for (int32 Index = ImageCopies.Num() - 1; Index >= 0; --Index)
    {
        if (ImageCopies[Index].Image == &Image)
        {
            WaitingBytes -= LMathLibrary::Min(WaitingBytes, ImageCopies[Index].Pixels->Size);
            ReleaseLater(MoveTemp(ImageCopies[Index].Pixels));
            ImageCopies.RemoveAt(Index);
        }
    }
}

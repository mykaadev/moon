#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "Assets/Images/Types/FImage.h"
#include "Assets/Images/Types/FImageArea.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

#include <cstring>

// The most bytes that wait for a frame, such as while a game loads meshes before its first one
static constexpr VkDeviceSize MostWaitingBytes = 128 * 1024 * 1024;

// How many bytes one frame takes before what else is loaded waits for the next
static constexpr VkDeviceSize FrameCopyBytes = 32 * 1024 * 1024;

TResult<void> MVulkanDevice::UploadLater(
    uint64 Owner, TArrayView<const uint8> Data, TArrayView<const FVulkanCopy> Copies)
{
    return UploadLater(Owner, static_cast<VkDeviceSize>(Data.Num()), Copies, [Data](uint8* Bytes)
    {
        std::memcpy(Bytes, Data.GetData(), Data.Num());
    });
}

TResult<void> MVulkanDevice::UploadLater(uint64 Owner, VkDeviceSize Bytes, TArrayView<const FVulkanCopy> Copies,
    const TFunction<void(uint8*)>& Fill)
{
    if (Bytes == 0)
    {
        return {};
    }
    TResult<TUniquePtr<FVulkanBuffer>> Staging = CreateStagingBuffer(Bytes);
    ENGINE_RETURN_IF_ERROR(Staging);
    FBufferCopy Copy;
    Copy.Owner = Owner;
    Copy.Bytes = Staging.StealValue();
    Copy.Runs.Append(Copies.GetData(), Copies.Num());
    Fill(static_cast<uint8*>(Copy.Bytes->Mapped));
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
        const VkExtent2D Size = GetLevelSize(Image, Level);
        VkBufferImageCopy Region;
        Region.bufferOffset = Offset;
        Region.imageSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_COLOR_BIT, Level, 0, 1);
        Region.imageExtent = VkExtent3D(Size.width, Size.height, 1);
        Regions.Add(Region);
        Offset += static_cast<VkDeviceSize>(
            LImagesLibrary::GetByteCount(static_cast<int32>(Size.width), static_cast<int32>(Size.height), 1, Source.Format));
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

bool MVulkanDevice::HasCopyRoom() const
{
    return WaitingBytes < FrameCopyBytes;
}

void MVulkanDevice::MakeReadable(FVulkanImage& Image)
{
    ImageCopies.Emplace().Image = &Image;
}

TResult<void> MVulkanDevice::LimitCopies(VkDeviceSize Added)
{
    WaitingBytes += Added;
    if (WaitingBytes <= MostWaitingBytes)
    {
        return {};
    }

    // Once it returns, the GPU is done with the copies, or was never given them
    TArray<TUniquePtr<FVulkanBuffer>> Copied;
    const TResult<void> Result = SubmitNow([this, &Copied](VkCommandBuffer Commands)
    {
        Copied = RecordCopies(Commands);
    });
    for (const TUniquePtr<FVulkanBuffer>& Buffer : Copied)
    {
        DestroyBuffer(*Buffer);
    }
    return Result;
}

TArray<TUniquePtr<FVulkanBuffer>> MVulkanDevice::RecordCopies(VkCommandBuffer Commands)
{
    TArray<TUniquePtr<FVulkanBuffer>> Copied;
    for (FBufferCopy& Copy : BufferCopies)
    {
        RecordRuns(Commands, *Copy.Bytes, Copy.Runs);
        Copied.Add(MoveTemp(Copy.Bytes));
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
        if (Copy.Pixels.IsValid())
        {
            LVulkanBarriersLibrary::Use(Commands, CurrentFrame, FGpuAccess(Image, EGpuUse::TransferWrite));
            vkCmdCopyBufferToImage(Commands, Copy.Pixels->Buffer, Image.Image, VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL,
                static_cast<uint32>(Copy.Regions.Num()), Copy.Regions.GetData());
            if (Copy.bMakeSmaller)
            {
                RecordSmallerSizes(Commands, Image, Copy.Regions);
            }
            Copied.Add(MoveTemp(Copy.Pixels));
        }
        LVulkanBarriersLibrary::Use(Commands, CurrentFrame, FGpuAccess(Image, EGpuUse::ShaderRead));
    }
    ImageCopies.Clear();
    WaitingBytes = 0;
    return Copied;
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

void MVulkanDevice::RecordSmallerSizes(
    VkCommandBuffer Commands, FVulkanImage& Image, TArrayView<const VkBufferImageCopy> Changed)
{
    TArray<VkRect2D> Areas;
    for (const VkBufferImageCopy& Copy : Changed)
    {
        Areas.Add(VkRect2D(VkOffset2D(Copy.imageOffset.x, Copy.imageOffset.y),
            VkExtent2D(Copy.imageExtent.width, Copy.imageExtent.height)));
    }

    // Each size is written, then read to fill the next; the GPU averages sRGB colors in linear light
    for (uint32 Level = 0; Level < Image.MipLevels; ++Level)
    {
        LVulkanBarriersLibrary::UseLevel(Commands, Image.Image, Level, EGpuUse::TransferWrite, EGpuUse::TransferRead);
        if (Level + 1 == Image.MipLevels)
        {
            break;
        }
        const TArray<VkImageBlit> Blits = MakeSmallerBlits(Image, Level, Areas);
        vkCmdBlitImage(Commands, Image.Image, VK_IMAGE_LAYOUT_TRANSFER_SRC_OPTIMAL, Image.Image,
            VK_IMAGE_LAYOUT_TRANSFER_DST_OPTIMAL, static_cast<uint32>(Blits.Num()), Blits.GetData(), VK_FILTER_LINEAR);
    }
    Image.LastUse = EGpuUse::TransferRead;
}

TArray<VkImageBlit> MVulkanDevice::MakeSmallerBlits(const FVulkanImage& Image, uint32 Level, TArray<VkRect2D>& Areas)
{
    const VkExtent2D From = GetLevelSize(Image, Level);
    const VkExtent2D To = GetLevelSize(Image, Level + 1);
    if (From.width % To.width != 0 || From.height % To.height != 0)
    {
        // Each smaller pixel mixes other shares of those under it, which a blit of an area alone would not
        Areas = {VkRect2D(VkOffset2D(0, 0), From)};
    }
    const uint32 Across = From.width / To.width;
    const uint32 Down = From.height / To.height;
    const auto GetCorner = [&From, &To](uint32 X, uint32 Y, int32 Z)
    {
        return VkOffset3D(static_cast<int32>(X * From.width / To.width), static_cast<int32>(Y * From.height / To.height), Z);
    };

    TArray<VkImageBlit> Blits;
    for (VkRect2D& Area : Areas)
    {
        // Every smaller pixel that has a changed one under it
        const uint32 Left = static_cast<uint32>(Area.offset.x) / Across;
        const uint32 Top = static_cast<uint32>(Area.offset.y) / Down;
        const uint32 Right =
            LMathLibrary::Min((static_cast<uint32>(Area.offset.x) + Area.extent.width + Across - 1) / Across, To.width);
        const uint32 Bottom =
            LMathLibrary::Min((static_cast<uint32>(Area.offset.y) + Area.extent.height + Down - 1) / Down, To.height);
        VkImageBlit& Blit = Blits.Emplace();
        Blit.srcSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_COLOR_BIT, Level, 0, 1);
        Blit.srcOffsets[0] = GetCorner(Left, Top, 0);
        Blit.srcOffsets[1] = GetCorner(Right, Bottom, 1);
        Blit.dstSubresource = VkImageSubresourceLayers(VK_IMAGE_ASPECT_COLOR_BIT, Level + 1, 0, 1);
        Blit.dstOffsets[0] = VkOffset3D(static_cast<int32>(Left), static_cast<int32>(Top), 0);
        Blit.dstOffsets[1] = VkOffset3D(static_cast<int32>(Right), static_cast<int32>(Bottom), 1);
        Area = VkRect2D(VkOffset2D(static_cast<int32>(Left), static_cast<int32>(Top)),
            VkExtent2D(Right - Left, Bottom - Top));
    }
    return Blits;
}

VkExtent2D MVulkanDevice::GetLevelSize(const FVulkanImage& Image, uint32 Level)
{
    return VkExtent2D(LMathLibrary::Max(Image.Extent.width >> Level, 1u), LMathLibrary::Max(Image.Extent.height >> Level, 1u));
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
            if (TUniquePtr<FVulkanBuffer>& Pixels = ImageCopies[Index].Pixels; Pixels.IsValid())
            {
                WaitingBytes -= LMathLibrary::Min(WaitingBytes, Pixels->Size);
                ReleaseLater(MoveTemp(Pixels));
            }
            ImageCopies.RemoveAt(Index);
        }
    }
}

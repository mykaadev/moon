#include "Rendering/Vulkan/Objects/MVulkanViewPictures.h"

MVulkanViewPictures::~MVulkanViewPictures()
{
    for (const TUniquePtr<FPicture>& Picture : Pictures)
    {
        Device.ReleaseLater(MoveTemp(Picture->Image));
    }
}

FVulkanImage& MVulkanViewPictures::Take(uint64 Key, VkExtent2D Size, uint64 Frame)
{
    TUniquePtr<FPicture>* Found = Pictures.FindByPredicate([Key](const TUniquePtr<FPicture>& Each) { return Each->Key == Key; });
    if (Found == nullptr)
    {
        Found = &Pictures.Emplace(MakeUnique<FPicture>());
        (*Found)->Key = Key;
    }
    FPicture& Picture = **Found;
    Picture.Frame = Frame;
    if (!Picture.Image.IsValid() || Picture.Image->Extent.width != Size.width || Picture.Image->Extent.height != Size.height)
    {
        Device.ReleaseLater(MoveTemp(Picture.Image));
        Picture.Image = Device.MakeTarget(Size, Format, Label, MoreUsage);
    }
    return *Picture.Image;
}

void MVulkanViewPictures::ReleaseUnused(uint64 Frame)
{
    for (int32 Index = Pictures.Num() - 1; Index >= 0; --Index)
    {
        if (Pictures[Index]->Frame + 1 < Frame)
        {
            Device.ReleaseLater(MoveTemp(Pictures[Index]->Image));
            Pictures.RemoveAt(Index);
        }
    }
}

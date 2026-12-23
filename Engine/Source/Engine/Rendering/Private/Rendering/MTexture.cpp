#include "Rendering/MTexture.h"

#include "Rendering/Vulkan/MVulkanAssetStore.h"
#include "Rendering/Vulkan/MVulkanDevice.h"

#include <imgui_impl_vulkan.h>

static constexpr FLogCategory LogRendering = FLogCategory("Rendering");

MTexture::MTexture(MVulkanAssetStore& InStore, TUniquePtr<FVulkanImage> InImage, FVector2 InSize)
    : Store(&InStore),
      Image(MoveTemp(InImage)),
      Size(InSize)
{
}

MTexture::~MTexture()
{
    Store->ReleaseTexture(MoveTemp(Image));
}

void MTexture::SwapImage(MTexture& Other)
{
    Swap(Image, Other.Image);
    Swap(Size, Other.Size);
}

bool MTexture::HasSharpPixels() const
{
    return Image->bSharpPixels;
}

uint64 MTexture::GetUITextureId() const
{
    // The UI's handle is made the first time the UI shows the texture
    if (Image->UIDescriptor == VK_NULL_HANDLE)
    {
        Image->UIDescriptor = ImGui_ImplVulkan_AddTexture(Image->View, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (Image->UIDescriptor == VK_NULL_HANDLE && !bToldNoUIRoom)
        {
            FLog::Error(LogRendering, "The UI has no room for more textures; a picture of {:.0f}x{:.0f} pixels does not show.", Size.X, Size.Y);
            bToldNoUIRoom = true;
        }
    }
    return reinterpret_cast<uint64>(Image->UIDescriptor);
}

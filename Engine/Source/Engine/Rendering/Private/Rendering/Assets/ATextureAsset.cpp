#include "Rendering/Assets/ATextureAsset.h"

#include "Rendering/Vulkan/Objects/MVulkanAssetStore.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

#include <imgui_impl_vulkan.h>

static constexpr FLogCategory LogRendering = FLogCategory("Rendering");

ATextureAsset::ATextureAsset(MVulkanAssetStore& InStore, TUniquePtr<FVulkanImage> InImage, FVector2 InSize)
    : Store(&InStore),
      Image(MoveTemp(InImage)),
      Size(InSize)
{
}

ATextureAsset::~ATextureAsset()
{
    Store->ReleaseTexture(MoveTemp(Image));
}

void ATextureAsset::SwapImage(ATextureAsset& Other)
{
    Swap(Image, Other.Image);
    Swap(Size, Other.Size);
    Swap(NormalMap, Other.NormalMap);
}

bool ATextureAsset::HasSharpPixels() const
{
    return Image->bSharpPixels;
}

uint64 ATextureAsset::GetUITextureId() const
{
    // The UI's handle is made the first time the UI shows the texture
    if (Image->UIDescriptor == VK_NULL_HANDLE)
    {
        Image->UIDescriptor = ImGui_ImplVulkan_AddTexture(Image->View, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
        if (Image->UIDescriptor == VK_NULL_HANDLE && !bToldNoUIRoom)
        {
            LLogLibrary::Error(LogRendering, "The UI has no room for more textures; a picture of {:.0f}x{:.0f} pixels does not show.", Size.X, Size.Y);
            bToldNoUIRoom = true;
        }
    }
    return reinterpret_cast<uint64>(Image->UIDescriptor);
}

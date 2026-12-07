#include "Rendering/MTexture.h"

#include "Rendering/Vulkan/MVulkanDevice.h"

#include <imgui_impl_vulkan.h>

MTexture::MTexture(MVulkanDevice& InDevice, TUniquePtr<FVulkanImage> InImage, FVector2 InSize)
    : Device(&InDevice),
      Image(MoveTemp(InImage)),
      Size(InSize)
{
}

MTexture::~MTexture()
{
    Device->ReleaseLater(MoveTemp(Image));
}

void MTexture::SwapImage(MTexture& Other)
{
    Swap(Image, Other.Image);
    Swap(Size, Other.Size);
}

uint64 MTexture::GetUITextureId() const
{
    // The UI's handle is made the first time the UI shows the texture
    if (Image->UIDescriptor == VK_NULL_HANDLE)
    {
        Image->UIDescriptor = ImGui_ImplVulkan_AddTexture(Image->View, VK_IMAGE_LAYOUT_SHADER_READ_ONLY_OPTIMAL);
    }
    return reinterpret_cast<uint64>(Image->UIDescriptor);
}

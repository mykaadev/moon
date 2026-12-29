#include "Rendering/Vulkan/Objects/MVulkanFlatLights.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanScenePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>

MVulkanFlatLights::~MVulkanFlatLights()
{
    for (int32 Slot = 0; Slot < FramesInFlight; ++Slot)
    {
        Device.ReleaseLater(MoveTemp(Lights[Slot]));
        Device.ReleaseLater(MoveTemp(Distances[Slot]));
    }
    for (FPicture& Picture : Pictures)
    {
        Device.ReleaseLater(MoveTemp(Picture.Image));
    }
}

void MVulkanFlatLights::Upload(int32 Slot, const FDrawList& List)
{
    const auto Copy = [this](TUniquePtr<FVulkanBuffer>& Buffer, const void* Data, size_t Bytes, FStringView Label)
    {
        if (Bytes > 0)
        {
            Device.ReserveBuffer(Buffer, Bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, Label);
            std::memcpy(Buffer->Mapped, Data, Bytes);
            Device.FlushBuffer(*Buffer);
        }
    };
    Copy(Lights[Slot], List.FlatLights.GetData(), static_cast<size_t>(List.FlatLights.Num()) * sizeof(FDrawFlatLight), "2D lights");
    Copy(Distances[Slot], List.FlatDistances.GetData(), static_cast<size_t>(List.FlatDistances.Num()) * sizeof(float), "Distances of 2D lights");
}

uint32 MVulkanFlatLights::Record(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawFlatView& View, uint64 Key, int32 Slot, uint64 Frame)
{
    const MGpuZone Zone(Frames, Commands, "GPU.FlatLights");
    const VkExtent2D Size = VkExtent2D(LMathLibrary::Max((static_cast<uint32>(View.Size.X) + 1) / 2, 1u), LMathLibrary::Max((static_cast<uint32>(View.Size.Y) + 1) / 2, 1u));
    FPicture* Picture = Pictures.FindByPredicate([Key](const FPicture& Each) { return Each.Key == Key; });
    if (Picture == nullptr)
    {
        Picture = &Pictures.Emplace();
        Picture->Key = Key;
    }
    Picture->Frame = Frame;
    if (!Picture->Image.IsValid() || Picture->Image->Extent.width != Size.width || Picture->Image->Extent.height != Size.height)
    {
        Device.ReleaseLater(MoveTemp(Picture->Image));
        Picture->Image = Device.MakeTarget(Size, MVulkanScenePipelines::LightFormat, "Light of a 2D scene");
    }

    // The light that is everywhere, then what each light adds
    FVulkanImage& Image = *Picture->Image;
    LVulkanBarriersLibrary::Use(Commands, Frame, FGpuAccess(Image, EGpuUse::ColorTarget));
    VkClearColorValue Even;
    Even.float32[0] = View.Even.R;
    Even.float32[1] = View.Even.G;
    Even.float32[2] = View.Even.B;
    Even.float32[3] = 1.0f;
    LVulkanPipelinesLibrary::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Size), Image.View, VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_CLEAR, Even);
    if (View.LightCount > 0)
    {
        LVulkanPipelinesLibrary::SetFullViewport(Commands, Size);
        const MVulkanScenePipelines& Pipelines = Frames.GetPipelines();
        Pipelines.Bind(Commands, EScenePipeline::FlatLights);
        FFlatLightConstants Constants;
        Constants.Lights = Lights[Slot]->Address + static_cast<VkDeviceSize>(View.FirstLight) * sizeof(FDrawFlatLight);
        Constants.Distances = Distances[Slot].IsValid() ? Distances[Slot]->Address : 0;
        Constants.Right = View.Right;
        Constants.Up = View.Up;
        Pipelines.PushConstants(Commands, Constants);
        vkCmdDraw(Commands, 4, static_cast<uint32>(View.LightCount), 0, 0);
        Frames.CountDraws(1);
    }
    vkCmdEndRendering(Commands);
    LVulkanBarriersLibrary::Use(Commands, Frame, FGpuAccess(Image, EGpuUse::ShaderRead));
    return Image.TextureIndex;
}

void MVulkanFlatLights::ReleaseUnused(uint64 Frame)
{
    for (int32 Index = Pictures.Num() - 1; Index >= 0; --Index)
    {
        if (Pictures[Index].Frame + 1 < Frame)
        {
            Device.ReleaseLater(MoveTemp(Pictures[Index].Image));
            Pictures.RemoveAt(Index);
        }
    }
}

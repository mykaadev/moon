#include "Rendering/Vulkan/Objects/MVulkanFlatLights.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Libraries/LVulkanBarriersLibrary.h"
#include "Rendering/Vulkan/Libraries/LVulkanPipelinesLibrary.h"
#include "Rendering/Vulkan/Objects/MGpuZone.h"
#include "Rendering/Vulkan/Objects/MVulkanFramePipelines.h"
#include "Rendering/Vulkan/Objects/MVulkanTiles.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>

MVulkanFlatLights::MVulkanFlatLights(MVulkanDevice& InDevice)
    : Device(InDevice),
      Pictures(InDevice, MVulkanFramePipelines::LightFormat, "Light of a 2D scene"),
      Bumps(InDevice, MVulkanFramePipelines::BumpFormat, "Bumps of a 2D scene")
{
}

MVulkanFlatLights::~MVulkanFlatLights()
{
    for (int32 Slot = 0; Slot < FramesInFlight; ++Slot)
    {
        Device.ReleaseLater(MoveTemp(Lights[Slot]));
        Device.ReleaseLater(MoveTemp(Closeness[Slot]));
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
    Copy(Closeness[Slot], List.FlatCloseness.GetData(), static_cast<size_t>(List.FlatCloseness.Num()) * sizeof(float), "Closeness of 2D lights");
}

void MVulkanFlatLights::ReleaseUnused(uint64 Frame)
{
    Pictures.ReleaseUnused(Frame);
    Bumps.ReleaseUnused(Frame);
}

uint32 MVulkanFlatLights::Record(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawList& List, const FDrawPass& Pass, int32 Index,
    const FVulkanBuffer& Vertices, const FVulkanBuffer& Indices, uint64 Key, int32 Slot, uint64 Frame)
{
    const uint32 BumpsIndex = RecordBumps(Commands, Frames, List, Pass, Index, Vertices, Indices, Key, Slot, Frame);
    const bool bBumps = BumpsIndex != 0;
    const MGpuZone Zone(Frames, Commands, "GPU.FlatLights");

    // Light on flat sprites changes slowly from place to place, so half the size does. That on bumps is as fine as they are
    const FDrawFlatView& View = Pass.FlatViews[Index];
    const uint32 Share = bBumps ? 1 : 2;
    const VkExtent2D Size = VkExtent2D(LMathLibrary::Max((static_cast<uint32>(View.Size.X) + Share - 1) / Share, 1u),
        LMathLibrary::Max((static_cast<uint32>(View.Size.Y) + Share - 1) / Share, 1u));

    // The light that is everywhere, then what each light adds. The sun is everywhere too, but the sides of bumps get more or less of it
    FVulkanImage& Image = Pictures.Take(Key, Size, Frame);
    LVulkanBarriersLibrary::Use(Commands, Frame, FGpuAccess(Image, EGpuUse::ColorTarget));
    const FLinearColor Even = bBumps ? View.Even : View.Even + View.Sun;
    VkClearColorValue Clear;
    Clear.float32[0] = Even.R;
    Clear.float32[1] = Even.G;
    Clear.float32[2] = Even.B;
    Clear.float32[3] = View.bFogThins ? 0.0f : 1.0f;
    LVulkanPipelinesLibrary::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Size), Image.View, VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_CLEAR, Clear);
    LVulkanPipelinesLibrary::SetFullViewport(Commands, Size);
    const auto Draw = [&](EFramePipeline Pipeline, int32 First, int32 Count)
    {
        if (Count == 0)
        {
            return;
        }
        const MVulkanFramePipelines& Pipelines = Frames.GetPipelines();
        Pipelines.Bind(Commands, Pipeline);
        FFlatLightConstants Constants;
        Constants.Lights = Lights[Slot]->Address + static_cast<VkDeviceSize>(First) * sizeof(FDrawFlatLight);
        Constants.Closeness = Closeness[Slot].IsValid() ? Closeness[Slot]->Address : 0;
        Constants.Right = View.Right;
        Constants.Up = View.Up;
        Constants.Bumps = BumpsIndex;
        Pipelines.PushConstants(Commands, Constants);
        vkCmdDraw(Commands, 4, static_cast<uint32>(Count), 0, 0);
        Frames.CountDraws(1);
    };
    Draw(bBumps ? EFramePipeline::FlatLightsOnBumps : EFramePipeline::FlatLights, View.FirstLight, View.LightCount + (bBumps ? 1 : 0));
    Draw(EFramePipeline::FlatFog, View.FirstLight + View.LightCount + 1, View.bFogThins ? 1 : 0);
    vkCmdEndRendering(Commands);
    LVulkanBarriersLibrary::Use(Commands, Frame, FGpuAccess(Image, EGpuUse::ShaderRead));
    return Image.TextureIndex;
}

uint32 MVulkanFlatLights::RecordBumps(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawList& List, const FDrawPass& Pass, int32 Index,
    const FVulkanBuffer& Vertices, const FVulkanBuffer& Indices, uint64 Key, int32 Slot, uint64 Frame)
{
    if (!Pass.Batches.ContainsByPredicate([Index](const FDrawBatch& Batch) { return Batch.FlatView == Index && Batch.bBumps; }))
    {
        return 0;
    }
    const MGpuZone Zone(Frames, Commands, "GPU.SpriteBumps");
    const FVector2 Shown = Pass.FlatViews[Index].Size;
    const VkExtent2D Size = VkExtent2D(LMathLibrary::Max(static_cast<uint32>(Shown.X), 1u), LMathLibrary::Max(static_cast<uint32>(Shown.Y), 1u));
    FVulkanImage& Image = Bumps.Take(Key, Size, Frame);
    LVulkanBarriersLibrary::Use(Commands, Frame, FGpuAccess(Image, EGpuUse::ColorTarget));
    LVulkanPipelinesLibrary::BeginRendering(Commands, VkRect2D(VkOffset2D(0, 0), Size), Image.View, VK_NULL_HANDLE, VK_ATTACHMENT_LOAD_OP_CLEAR);
    LVulkanPipelinesLibrary::SetFullViewport(Commands, Size);
    const MVulkanFramePipelines& Pipelines = Frames.GetPipelines();
    EFramePipeline Bound = EFramePipeline::SpriteBumps;
    Pipelines.Bind(Commands, Bound);
    const VkDeviceSize Offset = 0;
    vkCmdBindVertexBuffers(Commands, 0, 1, &Vertices.Buffer, &Offset);
    vkCmdBindIndexBuffer(Commands, Indices.Buffer, 0, VK_INDEX_TYPE_UINT32);
    for (const FDrawBatch& Batch : Pass.Batches)
    {
        // A flat sprite hides the bumps behind it. One that only adds light has nothing to hide them with, and water cut through shows them
        const FDrawWater* const Water = Batch.Water != IndexNone ? &List.Waters[Batch.Water] : nullptr;
        if (Batch.FlatView != Index || !Batch.bLit || Batch.bAdds || (Water != nullptr && Water->bCut))
        {
            continue;
        }
        const bool bTiles = Batch.Tiles != IndexNone;
        if (const EFramePipeline Wanted = bTiles ? EFramePipeline::TileBumps : Water != nullptr ? EFramePipeline::FlatWaterBumps : EFramePipeline::SpriteBumps;
            Wanted != Bound)
        {
            Bound = Wanted;
            Pipelines.Bind(Commands, Bound);
        }
        if (bTiles)
        {
            Frames.GetTiles().Record(Commands, Frames, List, Batch.Tiles, FFlatShade(), Slot);
            continue;
        }
        if (Water != nullptr)
        {
            Pipelines.PushConstants(Commands, FFlatWaterConstants(Batch.ViewportSize, *Water, FFlatShade(), 0));
        }
        else
        {
            Pipelines.PushConstants(Commands, FSpriteConstants(Batch.ViewportSize));
        }
        vkCmdDrawIndexed(Commands, Batch.IndexCount, 1, Batch.FirstIndex, 0, 0);
        Frames.CountDraws(1);
    }
    vkCmdEndRendering(Commands);
    LVulkanBarriersLibrary::Use(Commands, Frame, FGpuAccess(Image, EGpuUse::ShaderRead));
    return Image.TextureIndex;
}

#include "Rendering/Vulkan/Libraries/LVulkanLightGridLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>

void LVulkanLightGridLibrary::WriteConstants(FVulkanScenePass& Pass, FLightGridConstants& Constants)
{
    const FLightGrid& Grid = Pass.Scene->LightGrid;
    for (int32 Column = 0; Column < 4; ++Column)
    {
        Constants.ClipX[Column] = Grid.ViewProjection.M[Column][0];
        Constants.ClipY[Column] = Grid.ViewProjection.M[Column][1];
        Constants.ClipW[Column] = Grid.ViewProjection.M[Column][3];
    }
    Constants.Forward = Grid.Forward;
    Constants.SliceScale = Grid.SliceScale;
    Constants.SliceOffset = Grid.SliceOffset;
    Constants.LowestSlice = Grid.LowestSlice;
    Constants.LogSlices = Grid.bPerspective ? 1u : 0u;

    // Lights that reach no cell leave no names, and a buffer needs at least one item
    if (Grid.Lights.IsEmpty())
    {
        return;
    }
    FVulkanViewSlot& Slot = Pass.GetSlot();
    Constants.LightCount = static_cast<uint32>(Pass.Scene->Lights.Num());
    Constants.Lights = Write<FDrawLight>(Pass, Slot.Lights, Pass.Scene->Lights, "Lights");
    Constants.Cells = Write<FLightGridCell>(Pass, Slot.LightCells, Grid.Cells, "Light grid cells");
    Constants.Names = Write<uint32>(Pass, Slot.LightNames, Grid.Lights, "Light grid names");
}

template <typename Type>
VkDeviceAddress LVulkanLightGridLibrary::Write(
    FVulkanScenePass& Pass, TUniquePtr<FVulkanBuffer>& Buffer, TArrayView<const Type> Items, FStringView Label)
{
    const uint64 Bytes = static_cast<uint64>(Items.Num()) * sizeof(Type);
    Pass.Device->ReserveBuffer(Buffer, Bytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, Label);
    std::memcpy(Buffer->Mapped, Items.GetData(), Bytes);
    Pass.Device->FlushBuffer(*Buffer);
    return Buffer->Address;
}

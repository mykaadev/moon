#include "Rendering/Vulkan/Libraries/LVulkanLightGridLibrary.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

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
    Constants.Lights = Pass.Device->WriteBuffer<FDrawLight>(Slot.Lights, Pass.Scene->Lights, "Lights");
    Constants.Cells = Pass.Device->WriteBuffer<FLightGridCell>(Slot.LightCells, Grid.Cells, "Light grid cells");
    Constants.Names = Pass.Device->WriteBuffer<uint32>(Slot.LightNames, Grid.Lights, "Light grid names");
}

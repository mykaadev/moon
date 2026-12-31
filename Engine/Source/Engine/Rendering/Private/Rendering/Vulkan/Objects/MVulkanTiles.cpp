#include "Rendering/Vulkan/Objects/MVulkanTiles.h"

#include "Rendering/Types/FDrawList.h"
#include "Rendering/Types/FRenderTiles.h"
#include "Rendering/Vulkan/Objects/MVulkanFramePipelines.h"
#include "Rendering/Vulkan/Types/VulkanShaderTypes.h"

#include <cstring>

MVulkanTiles::MVulkanTiles(MVulkanDevice& InDevice) : Device(InDevice) {}

MVulkanTiles::~MVulkanTiles()
{
    for (int32 Slot = 0; Slot < FramesInFlight; ++Slot)
    {
        Device.ReleaseLater(MoveTemp(Chunks[Slot]));
        Device.ReleaseLater(MoveTemp(Cells[Slot]));
    }
}

void MVulkanTiles::Upload(int32 Slot, const FDrawList& List)
{
    if (List.TileChunks.IsEmpty())
    {
        return;
    }
    const size_t ChunkBytes = static_cast<size_t>(List.TileChunks.Num()) * sizeof(FDrawTileChunk);
    Device.ReserveBuffer(Chunks[Slot], ChunkBytes, VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Chunks of tiles");
    std::memcpy(Chunks[Slot]->Mapped, List.TileChunks.GetData(), ChunkBytes);
    Device.FlushBuffer(*Chunks[Slot]);

    // Straight from where the world keeps them
    static constexpr size_t CellBytes = sizeof(uint32) * FRenderTileChunk::Across * FRenderTileChunk::Across;
    Device.ReserveBuffer(Cells[Slot], CellBytes * static_cast<size_t>(List.TileCells.Num()), VK_BUFFER_USAGE_STORAGE_BUFFER_BIT, true, "Cells of tiles");
    uint8* const Out = static_cast<uint8*>(Cells[Slot]->Mapped);
    for (int32 Index = 0; Index < List.TileCells.Num(); ++Index)
    {
        std::memcpy(Out + CellBytes * static_cast<size_t>(Index), List.TileCells[Index]->GetData(), CellBytes);
    }
    Device.FlushBuffer(*Cells[Slot]);
}

void MVulkanTiles::Record(VkCommandBuffer Commands, MVulkanFrames& Frames, const FDrawList& List, int32 Index, const FFlatShade& Shade, int32 Slot) const
{
    const FDrawTiles& Tiles = List.Tiles[Index];
    FTileConstants Constants;
    Constants.Chunks = Chunks[Slot]->Address + static_cast<VkDeviceSize>(Tiles.FirstChunk) * sizeof(FDrawTileChunk);
    Constants.Cells = Cells[Slot]->Address;
    Constants.Origin = Tiles.Origin;
    Constants.Texture = Tiles.Texture;
    Constants.Right = Tiles.Right;
    Constants.Light = Shade.Light;
    Constants.Up = Tiles.Up;
    Constants.Tint = static_cast<uint32>(Tiles.Tint.R) | static_cast<uint32>(Tiles.Tint.G) << 8 | static_cast<uint32>(Tiles.Tint.B) << 16 | static_cast<uint32>(Tiles.Tint.A) << 24;
    Constants.PictureSize = Tiles.PictureSize;
    Constants.Step = Tiles.Step;
    Constants.First = Tiles.First;
    Constants.Pixel = Tiles.Pixel;
    Constants.Columns = Tiles.Columns;
    Constants.Count = Tiles.Count;
    Constants.NormalMap = Tiles.NormalMap;
    Constants.FogLooks = Shade.Looks;
    Constants.FogColor = Shade.FogColor;
    Constants.Fog = Shade.Fog;
    Frames.GetPipelines().PushConstants(Commands, Constants);
    vkCmdDraw(Commands, 4, static_cast<uint32>(Tiles.ChunkCount), 0, 0);
    Frames.CountDraws(1);
}

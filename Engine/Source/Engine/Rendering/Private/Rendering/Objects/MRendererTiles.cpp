#include "Rendering/Objects/MRenderer.h"

#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Types/FDrawList.h"
#include "Rendering/Types/FRenderTiles.h"
#include "Rendering/Vulkan/Objects/MVulkanDevice.h"

/** True when a flat piece with the corners Corners, in clip space without depth, is beside the picture */
static bool IsBeside(const FVector (&Corners)[4])
{
    int32 Left = 0;
    int32 Right = 0;
    int32 Above = 0;
    int32 Below = 0;
    int32 Behind = 0;
    for (const FVector& Corner : Corners)
    {
        Left += Corner.X < -Corner.Z ? 1 : 0;
        Right += Corner.X > Corner.Z ? 1 : 0;
        Above += Corner.Y < -Corner.Z ? 1 : 0;
        Below += Corner.Y > Corner.Z ? 1 : 0;
        Behind += Corner.Z <= 0.0f ? 1 : 0;
    }
    return Left == 4 || Right == 4 || Above == 4 || Below == 4 || Behind == 4;
}

void MRenderer::DrawTiles(const ATextureAsset& Texture, const FRenderTiles& Tiles, const FCameraView& View, const ATextureAsset* NormalMap)
{
    const FVector2 Size = GetOutputSize();
    const FVector2 Whole = Texture.GetSize();
    const FVector2 Step = Tiles.PictureSize + Tiles.Spacing;
    const int32 Columns = static_cast<int32>((Whole.X - Tiles.Offset.X + Tiles.Spacing.X) / LMathLibrary::Max(Step.X, 1.0f));
    const int32 Rows = static_cast<int32>((Whole.Y - Tiles.Offset.Y + Tiles.Spacing.Y) / LMathLibrary::Max(Step.Y, 1.0f));
    if (!Tiles.Chunks.IsValid() || Columns <= 0 || Rows <= 0 || Size.X <= 0.0f || Size.Y <= 0.0f)
    {
        return;
    }
    const auto ToShare = [Whole](FVector2 Pixels) { return FVector2(Pixels.X / Whole.X, Pixels.Y / Whole.Y); };
    FDrawTiles Drawn;
    Drawn.Origin = View.ToClip(Tiles.Origin, Size);
    Drawn.Right = View.ToClip(Tiles.Origin + Tiles.Right, Size) - Drawn.Origin;
    Drawn.Up = View.ToClip(Tiles.Origin + Tiles.Up, Size) - Drawn.Origin;
    Drawn.PictureSize = ToShare(Tiles.PictureSize);
    Drawn.Step = ToShare(Step);
    Drawn.First = ToShare(Tiles.Offset);
    Drawn.Pixel = ToShare(FVector2(1.0f, 1.0f));
    Drawn.Texture = Texture.Image->TextureIndex;
    Drawn.NormalMap = NormalMap != nullptr ? NormalMap->Image->TextureIndex : 0;
    Drawn.Columns = static_cast<uint32>(Columns);
    Drawn.Count = static_cast<uint32>(Columns * Rows);
    Drawn.FirstChunk = DrawList->TileChunks.Num();

    // Only what the view sees goes to the GPU, so a layer costs what of it is in the picture
    static constexpr float Across = static_cast<float>(FRenderTileChunk::Across);
    const FVector ChunkRight = Drawn.Right * Across;
    const FVector ChunkUp = Drawn.Up * Across;
    for (const FRenderTileChunk& Chunk : *Tiles.Chunks)
    {
        const FVector Corner = Drawn.Origin + ChunkRight * static_cast<float>(Chunk.X) + ChunkUp * static_cast<float>(Chunk.Y);
        const FVector Corners[4] = {Corner, Corner + ChunkRight, Corner + ChunkUp, Corner + ChunkRight + ChunkUp};
        if (IsBeside(Corners))
        {
            continue;
        }
        FDrawTileChunk& Seen = DrawList->TileChunks.Emplace();
        Seen.X = Chunk.X * FRenderTileChunk::Across;
        Seen.Y = Chunk.Y * FRenderTileChunk::Across;
        Seen.FirstCell = static_cast<uint32>(DrawList->TileCells.Num() * FRenderTileChunk::Across * FRenderTileChunk::Across);
        DrawList->TileCells.Add(Chunk.Cells);
    }
    Drawn.ChunkCount = DrawList->TileChunks.Num() - Drawn.FirstChunk;
    if (Drawn.ChunkCount == 0)
    {
        return;
    }
    FDrawBatch& Batch = AddBatch(false, Tiles.bLit);
    Batch.Tiles = DrawList->Tiles.Num();
    Batch.bBumps = NormalMap != nullptr;
    Drawn.Tint = GetViewColor(Tiles.Tint, Batch);
    DrawList->Tiles.Add(Drawn);
    ENGINE_TRACE_COUNTER("Render.TileChunks", Drawn.ChunkCount);
}

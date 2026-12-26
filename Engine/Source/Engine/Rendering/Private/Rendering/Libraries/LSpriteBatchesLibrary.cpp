#include "Rendering/Libraries/LSpriteBatchesLibrary.h"

TArray<FSpriteBatch> LSpriteBatchesLibrary::MakeBatches(TArrayView<const FRenderSprite> Sprites)
{
    TArray<FSpriteBatch> Batches;
    for (int32 Index = 0; Index < Sprites.Num(); ++Index)
    {
        if (!Batches.IsEmpty() && Batches.Last().Texture == Sprites[Index].Texture)
        {
            ++Batches.Last().Count;
            continue;
        }
        FSpriteBatch Batch;
        Batch.Texture = Sprites[Index].Texture;
        Batch.First = Index;
        Batch.Count = 1;
        Batches.Add(Batch);
    }
    return Batches;
}

void LSpriteBatchesLibrary::AddQuad(TArray<FRenderVertex>& Vertices, TArray<int32>& Indices, const FRenderSprite& Sprite,
    const FCameraView& Camera, FVector2 OutputSize, FVector2 TextureSize)
{
    // The sprite's right and up on the screen, turned counterclockwise by its angle
    const FVector2 Center = Camera.PlaneToScreen(Sprite.Center, OutputSize);
    const FVector2 Half = Sprite.Size * (Camera.PixelsPerCentimeter * 0.5f);
    const float Cosine = LMathLibrary::Cos(Sprite.Angle);
    const float Sine = LMathLibrary::Sin(Sprite.Angle);
    const FVector2 Right = FVector2(Cosine, -Sine) * Half.X;
    const FVector2 Up = FVector2(-Sine, -Cosine) * Half.Y;

    // The region, or the whole texture, as coordinates from 0 to 1
    FVector2 Min = FVector2(0.0f, 0.0f);
    FVector2 Max = FVector2(1.0f, 1.0f);
    if (Sprite.RegionSize.X > 0.0f && Sprite.RegionSize.Y > 0.0f && TextureSize.X > 0.0f && TextureSize.Y > 0.0f)
    {
        Min = FVector2(Sprite.RegionPosition.X / TextureSize.X, Sprite.RegionPosition.Y / TextureSize.Y);
        Max = FVector2((Sprite.RegionPosition.X + Sprite.RegionSize.X) / TextureSize.X,
            (Sprite.RegionPosition.Y + Sprite.RegionSize.Y) / TextureSize.Y);
    }

    // Clockwise from the top left corner
    const int32 First = Vertices.Num();
    FRenderVertex Vertex;
    Vertex.Color = Sprite.Tint;
    Vertex.Position = Center - Right + Up;
    Vertex.TextureCoordinate = Min;
    Vertices.Add(Vertex);
    Vertex.Position = Center + Right + Up;
    Vertex.TextureCoordinate = FVector2(Max.X, Min.Y);
    Vertices.Add(Vertex);
    Vertex.Position = Center + Right - Up;
    Vertex.TextureCoordinate = Max;
    Vertices.Add(Vertex);
    Vertex.Position = Center - Right - Up;
    Vertex.TextureCoordinate = FVector2(Min.X, Max.Y);
    Vertices.Add(Vertex);
    for (const int32 Corner : {0, 1, 2, 0, 2, 3})
    {
        Indices.Add(First + Corner);
    }
}

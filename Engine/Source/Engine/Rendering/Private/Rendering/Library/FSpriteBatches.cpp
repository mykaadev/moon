#include "Rendering/Library/FSpriteBatches.h"

TArray<FSpriteBatch> FSpriteBatches::MakeBatches(TArrayView<const FRenderSprite> Sprites)
{
    TArray<FSpriteBatch> Batches;
    for (int32 Index = 0; Index < Sprites.Num(); ++Index)
    {
        if (!Batches.IsEmpty() && Batches.Last().Texture == Sprites[Index].Texture)
        {
            ++Batches.Last().Count;
            continue;
        }
        Batches.Add({.Texture = Sprites[Index].Texture, .First = Index, .Count = 1});
    }
    return Batches;
}

void FSpriteBatches::AddQuad(TArray<FRenderVertex>& Vertices, TArray<int32>& Indices, const FRenderSprite& Sprite,
    const FCameraView& Camera, FVector2 OutputSize, FVector2 TextureSize)
{
    // The sprite's right and up on the screen, whose Y points down, turned counterclockwise by its angle
    const FVector2 Center = Camera.PlaneToScreen(Sprite.Center, OutputSize);
    const FVector2 Half = Sprite.Size * (Camera.PixelsPerCentimeter * 0.5f);
    const float Cosine = FMath::Cos(Sprite.Angle);
    const float Sine = FMath::Sin(Sprite.Angle);
    const FVector2 Right = FVector2{Cosine, -Sine} * Half.X;
    const FVector2 Up = FVector2{-Sine, -Cosine} * Half.Y;

    // The region, or the whole texture, as coordinates from 0 to 1
    FVector2 Min{0.0f, 0.0f};
    FVector2 Max{1.0f, 1.0f};
    if (Sprite.RegionSize.X > 0.0f && Sprite.RegionSize.Y > 0.0f && TextureSize.X > 0.0f && TextureSize.Y > 0.0f)
    {
        Min = {Sprite.RegionPosition.X / TextureSize.X, Sprite.RegionPosition.Y / TextureSize.Y};
        Max = {(Sprite.RegionPosition.X + Sprite.RegionSize.X) / TextureSize.X,
            (Sprite.RegionPosition.Y + Sprite.RegionSize.Y) / TextureSize.Y};
    }
    const int32 First = Vertices.Num();
    Vertices.Add({.Position = Center - Right + Up, .Color = Sprite.Tint, .TextureCoordinate = Min});
    Vertices.Add({.Position = Center + Right + Up, .Color = Sprite.Tint, .TextureCoordinate = {Max.X, Min.Y}});
    Vertices.Add({.Position = Center + Right - Up, .Color = Sprite.Tint, .TextureCoordinate = Max});
    Vertices.Add({.Position = Center - Right - Up, .Color = Sprite.Tint, .TextureCoordinate = {Min.X, Max.Y}});
    for (const int32 Corner : {0, 1, 2, 0, 2, 3})
    {
        Indices.Add(First + Corner);
    }
}

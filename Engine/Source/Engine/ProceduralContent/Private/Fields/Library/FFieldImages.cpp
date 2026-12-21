#include "Fields/Library/FFieldImages.h"

#include "Noise/Library/FNoise.h"

FImage FFieldImages::FromValues(const TGrid2D<float>& Field, float Min, float Max)
{
    FImage Image = MakeImage(Field.GetWidth(), Field.GetHeight());
    const float Range = FMath::Max(Max - Min, FMath::SmallNumber);
    for (int32 Y = 0; Y < Field.GetHeight(); ++Y)
    {
        for (int32 X = 0; X < Field.GetWidth(); ++X)
        {
            const float Share = FMath::Clamp((Field.Get(X, Y) - Min) / Range, 0.0f, 1.0f);
            const uint8 Gray = static_cast<uint8>(FMath::RoundToInt(Share * 255.0f));
            SetPixel(Image, X, Y, FColor(Gray, Gray, Gray, 255));
        }
    }
    return Image;
}

FImage FFieldImages::FromIndices(const TGrid2D<int32>& Field, TArrayView<const FColor> Colors)
{
    FImage Image = MakeImage(Field.GetWidth(), Field.GetHeight());
    for (int32 Y = 0; Y < Field.GetHeight(); ++Y)
    {
        for (int32 X = 0; X < Field.GetWidth(); ++X)
        {
            const int32 Index = Field.Get(X, Y);
            const bool bKnown = Index >= 0 && Index < Colors.Num();
            SetPixel(Image, X, Y, bKnown ? Colors[Index] : FColor(255, 0, 255, 255));
        }
    }
    return Image;
}

FImage FFieldImages::FromNoise(const FNoiseSettings& Settings, uint64 Seed, FVector2 Center, float Size, int32 Pixels)
{
    const int32 Side = FMath::Clamp(Pixels, 1, 4096);
    const float CellSize = FMath::Max(Size, 1.0f) / static_cast<float>(Side);
    const FVector2 Origin = Center - FVector2::One() * (CellSize * static_cast<float>(Side - 1) * 0.5f);
    TGrid2D<float> Field(Side, Side, CellSize, Origin, 0.0f);
    Field.Fill([&](int32, int32, FVector2 Location) { return FNoise::Sample(Settings, Seed, Location); });
    return FromValues(Field, -1.0f, 1.0f);
}

FImage FFieldImages::MakeImage(int32 Width, int32 Height)
{
    FImage Image;
    Image.Width = FMath::Max(Width, 0);
    Image.Height = FMath::Max(Height, 0);
    Image.bSrgb = true;
    Image.Format = EImageFormat::Rgba8;
    Image.Pixels.SetNum(Image.Width * Image.Height * 4, 0);
    return Image;
}

void FFieldImages::SetPixel(FImage& Image, int32 X, int32 Y, FColor Color)
{
    const int32 Index = (Y * Image.Width + X) * 4;
    Image.Pixels[Index] = Color.R;
    Image.Pixels[Index + 1] = Color.G;
    Image.Pixels[Index + 2] = Color.B;
    Image.Pixels[Index + 3] = Color.A;
}

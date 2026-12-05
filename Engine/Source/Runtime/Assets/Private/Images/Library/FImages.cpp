#include "Images/Library/FImages.h"

#include "Profiling/MTraceScope.h"

#include <cmath>

int32 FImages::GetMipCount(int32 Width, int32 Height)
{
    int32 Count = 1;
    for (int32 Largest = FMath::Max(Width, Height); Largest > 1; Largest /= 2)
    {
        ++Count;
    }
    return Count;
}

void FImages::MakeMips(FImage& Image)
{
    ENGINE_TRACE_SCOPE("Images.MakeMips");
    if (Image.Width <= 0 || Image.Height <= 0)
    {
        return;
    }

    // Each stored value in linear light, for sRGB images
    float ToLinear[256];
    for (int32 Value = 0; Value < 256; ++Value)
    {
        const float Encoded = static_cast<float>(Value) / 255.0f;
        ToLinear[Value] = Encoded <= 0.04045f ? Encoded / 12.92f : std::pow((Encoded + 0.055f) / 1.055f, 2.4f);
    }
    const auto ToStored = [](float Linear)
    {
        const float Encoded = Linear <= 0.0031308f ? Linear * 12.92f : 1.055f * std::pow(Linear, 1.0f / 2.4f) - 0.055f;
        return static_cast<uint8>(FMath::Clamp(Encoded * 255.0f + 0.5f, 0.0f, 255.0f));
    };

    const int32 Count = GetMipCount(Image.Width, Image.Height);
    Image.Pixels.SetNum(Image.Width * Image.Height * 4);
    int32 SourceStart = 0;
    int32 Width = Image.Width;
    int32 Height = Image.Height;
    for (int32 Level = 1; Level < Count; ++Level)
    {
        const int32 NextWidth = FMath::Max(Width / 2, 1);
        const int32 NextHeight = FMath::Max(Height / 2, 1);
        const int32 Start = Image.Pixels.Num();
        Image.Pixels.SetNum(Start + NextWidth * NextHeight * 4);
        for (int32 Row = 0; Row < NextHeight; ++Row)
        {
            for (int32 Column = 0; Column < NextWidth; ++Column)
            {
                const int32 Rows[2] = {FMath::Min(Row * 2, Height - 1), FMath::Min(Row * 2 + 1, Height - 1)};
                const int32 Columns[2] = {FMath::Min(Column * 2, Width - 1), FMath::Min(Column * 2 + 1, Width - 1)};
                for (int32 Channel = 0; Channel < 4; ++Channel)
                {
                    const bool bLinear = Image.bSrgb && Channel < 3;
                    float Sum = 0.0f;
                    for (const int32 From : Rows)
                    {
                        for (const int32 Across : Columns)
                        {
                            const uint8 Value = Image.Pixels[SourceStart + (From * Width + Across) * 4 + Channel];
                            Sum += bLinear ? ToLinear[Value] : static_cast<float>(Value);
                        }
                    }
                    const float Average = Sum * 0.25f;
                    Image.Pixels[Start + (Row * NextWidth + Column) * 4 + Channel] = bLinear ? ToStored(Average) : static_cast<uint8>(FMath::Min(Average + 0.5f, 255.0f));
                }
            }
        }
        SourceStart = Start;
        Width = NextWidth;
        Height = NextHeight;
    }
    Image.MipCount = Count;
}

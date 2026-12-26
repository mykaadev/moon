#include "Platform/Libraries/LSplashPictureLibrary.h"

#include "Core/Misc/Libraries/LMemoryLibrary.h"

// The colors of the design
static constexpr uint32 Sky = 0x111317;
static constexpr uint32 SkyGlow = 0x1A1E26;
static constexpr uint32 Border = 0x23272F;
static constexpr uint32 Star = 0xC9D6F5;
static constexpr uint32 Accent = 0x86A9F4;
static constexpr uint32 BarBack = 0x1D2027;

FSplashPictureData LSplashPictureLibrary::Make(float Scale)
{
    FSplashPictureData Data;
    Data.Scale = Scale;
    Data.Width = LMathLibrary::RoundToInt(static_cast<float>(FSplashPictureData::DesignWidth) * Scale);
    Data.Height = LMathLibrary::RoundToInt(static_cast<float>(FSplashPictureData::DesignHeight) * Scale);
    Data.Still.SetNum(Data.Width * Data.Height);
    const int32 Line = LMathLibrary::Max(1, LMathLibrary::RoundToInt(Scale));
    for (int32 Column = 0; Column < Data.Width; ++Column)
    {
        const float X = (static_cast<float>(Column) + 0.5f) / Scale;
        const float Ridge = GetRidge(X);
        for (int32 Row = 0; Row < Data.Height; ++Row)
        {
            // The sky glows at the top left, and fades out at 62 % of the way to its far corner
            const float Y = (static_cast<float>(Row) + 0.5f) / Scale;
            const float GlowX = (X / 600.0f - 0.3f) / (0.7f * 1.414f);
            const float GlowY = (Y / 250.0f - 0.2f) / (0.8f * 1.414f);
            uint32 Color = Mix(SkyGlow, Sky, LMathLibrary::Sqrt(GlowX * GlowX + GlowY * GlowY) / 0.62f);

            // The hills, darker toward the bottom, with light along their edge
            const float Below = (Y - Ridge) * Scale;
            Color = Mix(Color, Mix(0x191D25, 0x121419, (Y - 120.0f) / 130.0f), LMathLibrary::Clamp(Below + 0.5f, 0.0f, 1.0f) * 0.9f);
            const float Along = (X - 195.0f) / 405.0f;
            const float Rim = Along < 0.55f ? Along / 0.55f : 1.0f - 0.4f * (Along - 0.55f) / 0.45f;
            Color = Mix(Color, Accent, LMathLibrary::Clamp(1.0f - LMathLibrary::Abs(Below) / Scale, 0.0f, 1.0f) * LMathLibrary::Clamp(Rim, 0.0f, 1.0f) * 0.25f);

            const bool bBorder = Column < Line || Row < Line || Column >= Data.Width - Line || Row >= Data.Height - Line;
            Data.Still[Row * Data.Width + Column] = bBorder ? Border : Color;
        }
    }
    return Data;
}

void LSplashPictureLibrary::Draw(const FSplashPictureData& Data, TArrayView<uint32> Pixels, float Seconds, float Progress, float MoonX)
{
    LMemoryLibrary::Copy(Pixels.GetData(), Data.Still.GetData(), static_cast<size_t>(Data.Still.Num()) * sizeof(uint32));
    DrawStars(Data, Pixels, Seconds);
    DrawMoon(Data, Pixels, Seconds, MoonX);

    // The bar of the progress, two points high, along the bottom
    const float Filled = static_cast<float>(Data.Width) * LMathLibrary::Clamp(Progress, 0.0f, 1.0f);
    for (int32 Row = Data.Height - LMathLibrary::RoundToInt(2.0f * Data.Scale); Row < Data.Height; ++Row)
    {
        for (int32 Column = 0; Column < Data.Width; ++Column)
        {
            Pixels[Row * Data.Width + Column] = Mix(BarBack, Accent, Filled - static_cast<float>(Column));
        }
    }
}

void LSplashPictureLibrary::DrawStars(const FSplashPictureData& Data, TArrayView<uint32> Pixels, float Seconds)
{
    const auto Wrap = [](float Value, float Size)
    {
        return Value - Size * LMathLibrary::Floor(Value / Size);
    };
    for (int32 Index = 0; Index < 34; ++Index)
    {
        // Spread over the sky with no pattern that one sees, and the same each time
        const float Number = static_cast<float>(Index);
        const float X = Wrap(Number * 197.3f, 596.0f);
        const float Y = Wrap(Number * 83.7f + static_cast<float>(Index % 5) * 31.0f, 160.0f);
        const float Wave = LMathLibrary::Sin(Seconds * (0.8f + static_cast<float>(Index % 3) * 0.5f) + Number);
        const float Light = 0.12f + static_cast<float>(Index % 4) * 0.06f + 0.12f * Wave;
        const int32 Size = LMathLibrary::Max(1, LMathLibrary::RoundToInt((Index % 7 == 0 ? 2.0f : 1.0f) * Data.Scale));
        const int32 Left = static_cast<int32>(X * Data.Scale);
        const int32 Top = static_cast<int32>(Y * Data.Scale);
        for (int32 Row = Top; Row < LMathLibrary::Min(Top + Size, Data.Height); ++Row)
        {
            for (int32 Column = Left; Column < LMathLibrary::Min(Left + Size, Data.Width); ++Column)
            {
                uint32& Pixel = Pixels[Row * Data.Width + Column];
                Pixel = Mix(Pixel, Star, Light);
            }
        }
    }
}

void LSplashPictureLibrary::DrawMoon(const FSplashPictureData& Data, TArrayView<uint32> Pixels, float Seconds, float MoonX)
{
    // The moon is drawn on a board of 18 units that is 50 points wide
    static constexpr float Unit = 50.0f / 18.0f;
    static constexpr float Radius = 8.5f * Unit;
    const float Phase = Ease((Seconds - 0.15f) / 0.9f);
    const float Shown = Ease(Seconds / 0.3f);
    const float CenterX = MoonX - 0.18f * Unit;
    const float CenterY = 125.0f - 0.32f * Unit;
    const float ShadowX = CenterX + 2.93f * Unit * Phase;
    const float ShadowY = CenterY - 2.93f * Unit * Phase;
    const float ShadowRadius = LMathLibrary::Lerp(8.9f, 7.425f, Phase) * Unit;
    const float Pulse = Seconds > 1.2f ? 0.5f + 0.5f * LMathLibrary::Sin((Seconds - 1.2f) * 2.2f) : 0.0f;
    const float GlowSize = 10.0f * Phase + 4.0f * Pulse;
    const float Reach = Radius + 30.0f;
    const int32 Top = LMathLibrary::Max(0, static_cast<int32>((CenterY - Reach) * Data.Scale));
    const int32 Bottom = LMathLibrary::Min(Data.Height, static_cast<int32>((CenterY + Reach) * Data.Scale));
    const int32 Left = LMathLibrary::Max(0, static_cast<int32>((CenterX - Reach) * Data.Scale));
    const int32 Right = LMathLibrary::Min(Data.Width, static_cast<int32>((CenterX + Reach) * Data.Scale));
    for (int32 Row = Top; Row < Bottom; ++Row)
    {
        for (int32 Column = Left; Column < Right; ++Column)
        {
            const float X = (static_cast<float>(Column) + 0.5f) / Data.Scale;
            const float Y = (static_cast<float>(Row) + 0.5f) / Data.Scale;
            const float Disc = LMathLibrary::Sqrt((X - CenterX) * (X - CenterX) + (Y - CenterY) * (Y - CenterY)) - Radius;
            const float Shadow = ShadowRadius - LMathLibrary::Sqrt((X - ShadowX) * (X - ShadowX) + (Y - ShadowY) * (Y - ShadowY));
            const float Crescent = LMathLibrary::Max(Disc, Shadow);
            uint32& Pixel = Pixels[Row * Data.Width + Column];
            if (GlowSize > 0.1f && Crescent > 0.0f)
            {
                const float Far = Crescent / GlowSize;
                Pixel = Mix(Pixel, Accent, 0.35f * LMathLibrary::Exp(-2.0f * Far * Far) * Shown);
            }
            Pixel = Mix(Pixel, Accent, LMathLibrary::Clamp(0.5f - Disc * Data.Scale, 0.0f, 1.0f) * 0.07f * Shown);
            Pixel = Mix(Pixel, Accent, LMathLibrary::Clamp(0.5f - Crescent * Data.Scale, 0.0f, 1.0f) * Shown);
        }
    }
}

float LSplashPictureLibrary::GetRidge(float X)
{
    // Three curves, each from the end of the one before: its start, its two handles and its end
    static constexpr FVector2 Points[] = {
        FVector2(195.0f, 250.0f), FVector2(280.0f, 247.0f), FVector2(322.0f, 226.0f), FVector2(384.0f, 223.0f),
        FVector2(446.0f, 220.0f), FVector2(456.0f, 226.0f), FVector2(494.0f, 206.0f),
        FVector2(532.0f, 186.0f), FVector2(562.0f, 186.0f), FVector2(600.0f, 194.0f),
    };
    if (X <= Points[0].X)
    {
        return 1000.0f;
    }
    int32 First = 0;
    while (First < 6 && X > Points[First + 3].X)
    {
        First += 3;
    }

    // X grows along each curve, so halving finds the place of X on it
    const auto At = [First](float Time, float FVector2::* Axis)
    {
        const float Rest = 1.0f - Time;
        return Rest * Rest * Rest * Points[First].*Axis + 3.0f * Rest * Rest * Time * Points[First + 1].*Axis
            + 3.0f * Rest * Time * Time * Points[First + 2].*Axis + Time * Time * Time * Points[First + 3].*Axis;
    };
    float Low = 0.0f;
    float High = 1.0f;
    for (int32 Step = 0; Step < 16; ++Step)
    {
        const float Middle = (Low + High) * 0.5f;
        (At(Middle, &FVector2::X) < X ? Low : High) = Middle;
    }
    return At(Low, &FVector2::Y);
}

float LSplashPictureLibrary::Ease(float Time)
{
    const float Left = 1.0f - LMathLibrary::Clamp(Time, 0.0f, 1.0f);
    return 1.0f - Left * Left * Left;
}

uint32 LSplashPictureLibrary::Mix(uint32 A, uint32 B, float Amount)
{
    const uint32 Part = static_cast<uint32>(LMathLibrary::Clamp(Amount, 0.0f, 1.0f) * 256.0f);
    const uint32 RedBlue = (((A & 0xFF00FF) * (256 - Part) + (B & 0xFF00FF) * Part) >> 8) & 0xFF00FF;
    const uint32 Green = (((A & 0x00FF00) * (256 - Part) + (B & 0x00FF00) * Part) >> 8) & 0x00FF00;
    return RedBlue | Green;
}

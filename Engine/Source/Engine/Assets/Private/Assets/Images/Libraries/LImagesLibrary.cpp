#include "Assets/Images/Libraries/LImagesLibrary.h"

#include "Core/Math/Types/FLinearColor.h"
#include "Core/Misc/Libraries/LMemoryLibrary.h"
#include "Core/Profiling/Objects/MTraceScope.h"

// The tables that turn stored sRGB values into linear light and back
struct LImagesLibrary::FSrgbTable final
{
    /** How many equal steps of linear light the table back into stored values has */
    static constexpr int32 EncodeSteps = 4096;

    /** Each stored value in linear light */
    float ToLinear[256] = {};

    /** The light halfway between each stored value and the next */
    float Halfway[255] = {};

    /** The stored value nearest to the start of each step of light */
    uint8 ToStored[EncodeSteps] = {};

    /** The tables, made on first use */
    [[nodiscard]] static const FSrgbTable& Get()
    {
        static const FSrgbTable Table = Make();
        return Table;
    }

    /** Value as it is averaged: in linear light with Table, as stored without one */
    [[nodiscard]] static float Decode(const FSrgbTable* Table, uint8 Value)
    {
        return Table != nullptr ? Table->ToLinear[Value] : static_cast<float>(Value);
    }

    /** The stored value nearest to Linear */
    [[nodiscard]] uint8 Encode(float Linear) const
    {
        uint8 Value = ToStored[LMathLibrary::Clamp(static_cast<int32>(Linear * EncodeSteps), 0, EncodeSteps - 1)];
        while (Value < 255 && Linear > Halfway[Value])
        {
            ++Value;
        }
        return Value;
    }

    /** Fills the tables */
    [[nodiscard]] static FSrgbTable Make()
    {
        FSrgbTable Table;
        for (int32 Value = 0; Value < 256; ++Value)
        {
            Table.ToLinear[Value] = FLinearColor::FromColor(FColor(static_cast<uint8>(Value), 0, 0, 255)).R;
        }
        for (int32 Value = 0; Value < 255; ++Value)
        {
            Table.Halfway[Value] = (Table.ToLinear[Value] + Table.ToLinear[Value + 1]) * 0.5f;
        }
        uint8 Nearest = 0;
        for (int32 Step = 0; Step < EncodeSteps; ++Step)
        {
            const float Linear = static_cast<float>(Step) / EncodeSteps;
            while (Nearest < 255 && Linear > Table.Halfway[Nearest])
            {
                ++Nearest;
            }
            Table.ToStored[Step] = Nearest;
        }
        return Table;
    }
};

int32 LImagesLibrary::GetMipCount(int32 Width, int32 Height)
{
    int32 Count = 1;
    for (int32 Largest = LMathLibrary::Max(Width, Height); Largest > 1; Largest /= 2)
    {
        ++Count;
    }
    return Count;
}

int64 LImagesLibrary::GetByteCount(int32 Width, int32 Height, int32 MipCount, EImageFormat Format)
{
    int64 Bytes = 0;
    for (int32 Level = 0; Level < MipCount && Level < 32; ++Level)
    {
        const int64 LevelWidth = LMathLibrary::Max(Width >> Level, 1);
        const int64 LevelHeight = LMathLibrary::Max(Height >> Level, 1);
        Bytes += Format == EImageFormat::Rgba8 ? LevelWidth * LevelHeight * 4
                                               : ((LevelWidth + 3) / 4) * ((LevelHeight + 3) / 4) * 16;
    }
    return Bytes;
}

FStringView LImagesLibrary::GetFormatName(EImageFormat Format)
{
    return Format == EImageFormat::Bc7 ? FStringView("BC7") : FStringView("RGBA8");
}

TResult<FImage> LImagesLibrary::Crop(const FImage& Image, int32 X, int32 Y, int32 Width, int32 Height)
{
    if (Image.Format != EImageFormat::Rgba8)
    {
        return MakeError("Pixels are cut from RGBA8 images, not from {} blocks.", GetFormatName(Image.Format));
    }
    const int32 Left = LMathLibrary::Max(X, 0);
    const int32 Top = LMathLibrary::Max(Y, 0);
    const int32 Right = LMathLibrary::Min(X + Width, Image.Width);
    const int32 Bottom = LMathLibrary::Min(Y + Height, Image.Height);
    if (Right <= Left || Bottom <= Top)
    {
        return MakeError("The area {}x{} at {}, {} lies outside the {}x{} image.", Width, Height, X, Y, Image.Width,
            Image.Height);
    }

    FImage Cropped;
    Cropped.Width = Right - Left;
    Cropped.Height = Bottom - Top;
    Cropped.bSrgb = Image.bSrgb;
    Cropped.bSharpPixels = Image.bSharpPixels;
    const int32 RowBytes = Cropped.Width * 4;
    Cropped.Pixels.SetNum(RowBytes * Cropped.Height);
    for (int32 Row = 0; Row < Cropped.Height; ++Row)
    {
        const int64 From = (static_cast<int64>(Top + Row) * Image.Width + Left) * 4;
        LMemoryLibrary::Copy(&Cropped.Pixels[Row * RowBytes], &Image.Pixels[From], static_cast<size_t>(RowBytes));
    }
    return Cropped;
}

TResult<FImage> LImagesLibrary::Shrink(const FImage& Image, int32 MaxSide)
{
    const int32 Longest = LMathLibrary::Max(Image.Width, Image.Height);
    if (Longest <= MaxSide)
    {
        return Crop(Image, 0, 0, Image.Width, Image.Height);
    }
    if (Image.Format != EImageFormat::Rgba8 || MaxSide < 1)
    {
        return MakeError("Only RGBA8 images are made smaller, to 1 pixel or more.");
    }
    const double Scale = static_cast<double>(MaxSide) / Longest;
    FImage Small;
    Small.Width = LMathLibrary::Max(static_cast<int32>(Image.Width * Scale + 0.5), 1);
    Small.Height = LMathLibrary::Max(static_cast<int32>(Image.Height * Scale + 0.5), 1);
    Small.bSrgb = Image.bSrgb;
    Small.bSharpPixels = Image.bSharpPixels;
    Small.Pixels.SetNum(Small.Width * Small.Height * 4);
    const FSrgbTable* const Srgb = Image.bSrgb ? &FSrgbTable::Get() : nullptr;

    // Each new pixel is the average of what it covers, also of parts of pixels: first across, then down
    TArray<float> Across;
    Across.SetNum(Small.Width * Image.Height * 4);
    const float StepX = static_cast<float>(Image.Width) / static_cast<float>(Small.Width);
    const float StepY = static_cast<float>(Image.Height) / static_cast<float>(Small.Height);
    for (int32 Row = 0; Row < Image.Height; ++Row)
    {
        const uint8* const Source = Image.Pixels.GetData() + static_cast<int64>(Row) * Image.Width * 4;
        for (int32 Column = 0; Column < Small.Width; ++Column)
        {
            const float Start = static_cast<float>(Column) * StepX;
            const float End = Start + StepX;
            float Sum[4] = {};
            for (int32 From = static_cast<int32>(Start); From < Image.Width && static_cast<float>(From) < End; ++From)
            {
                const float Share = LMathLibrary::Min(End, static_cast<float>(From + 1)) - LMathLibrary::Max(Start, static_cast<float>(From));
                for (int32 Channel = 0; Channel < 4; ++Channel)
                {
                    const uint8 Value = Source[From * 4 + Channel];
                    Sum[Channel] += Share * (Channel < 3 ? FSrgbTable::Decode(Srgb, Value) : static_cast<float>(Value));
                }
            }
            for (int32 Channel = 0; Channel < 4; ++Channel)
            {
                Across[(Row * Small.Width + Column) * 4 + Channel] = Sum[Channel] / StepX;
            }
        }
    }
    for (int32 Row = 0; Row < Small.Height; ++Row)
    {
        const float Start = static_cast<float>(Row) * StepY;
        const float End = Start + StepY;
        for (int32 Column = 0; Column < Small.Width; ++Column)
        {
            float Sum[4] = {};
            for (int32 From = static_cast<int32>(Start); From < Image.Height && static_cast<float>(From) < End; ++From)
            {
                const float Share = LMathLibrary::Min(End, static_cast<float>(From + 1)) - LMathLibrary::Max(Start, static_cast<float>(From));
                for (int32 Channel = 0; Channel < 4; ++Channel)
                {
                    Sum[Channel] += Share * Across[(From * Small.Width + Column) * 4 + Channel];
                }
            }
            for (int32 Channel = 0; Channel < 4; ++Channel)
            {
                const float Value = Sum[Channel] / StepY;
                Small.Pixels[(Row * Small.Width + Column) * 4 + Channel] =
                    Channel < 3 && Srgb != nullptr ? Srgb->Encode(Value) : static_cast<uint8>(LMathLibrary::Min(Value + 0.5f, 255.0f));
            }
        }
    }
    return Small;
}

TResult<void> LImagesLibrary::MakeMips(FImage& Image, float Cutoff)
{
    ENGINE_TRACE_SCOPE("Images.MakeMips");
    if (Image.Format != EImageFormat::Rgba8)
    {
        return MakeError("Smaller sizes are made from RGBA8 pixels, not from {} blocks.", GetFormatName(Image.Format));
    }
    if (Image.Width <= 0 || Image.Height <= 0)
    {
        return {};
    }
    const FSrgbTable* const Srgb = Image.bSrgb ? &FSrgbTable::Get() : nullptr;
    const int32 Count = GetMipCount(Image.Width, Image.Height);
    Image.Pixels.SetNum(Image.Width * Image.Height * 4);
    int32 SourceStart = 0;
    int32 Width = Image.Width;
    int32 Height = Image.Height;
    for (int32 Level = 1; Level < Count; ++Level)
    {
        const int32 Start = Image.Pixels.Num();
        AddHalfSize(Image, SourceStart, Width, Height, Srgb);
        SourceStart = Start;
        Width = LMathLibrary::Max(Width / 2, 1);
        Height = LMathLibrary::Max(Height / 2, 1);
    }
    Image.MipCount = Count;
    if (Cutoff > 0.0f)
    {
        KeepCoverage(Image, Cutoff);
    }
    return {};
}

void LImagesLibrary::AddHalfSize(FImage& Image, int32 SourceStart, int32 Width, int32 Height, const FSrgbTable* Srgb)
{
    const int32 NextWidth = LMathLibrary::Max(Width / 2, 1);
    const int32 NextHeight = LMathLibrary::Max(Height / 2, 1);
    TArray<int32> ColumnFrom;
    TArray<float> ColumnWeight;
    TArray<int32> RowFrom;
    TArray<float> RowWeight;
    const int32 ColumnTaps = MakeTaps(Width, NextWidth, ColumnFrom, ColumnWeight);
    const int32 RowTaps = MakeTaps(Height, NextHeight, RowFrom, RowWeight);
    const int32 Start = Image.Pixels.Num();
    Image.Pixels.SetNum(Start + NextWidth * NextHeight * 4);
    const uint8* const Source = Image.Pixels.GetData() + SourceStart;
    uint8* const Target = Image.Pixels.GetData() + Start;
    for (int32 Row = 0; Row < NextHeight; ++Row)
    {
        for (int32 Column = 0; Column < NextWidth; ++Column)
        {
            float Sum[4] = {};
            for (int32 Down = 0; Down < RowTaps; ++Down)
            {
                const uint8* const SourceRow = Source + RowFrom[Row * 3 + Down] * Width * 4;
                const float RowShare = RowWeight[Row * 3 + Down];
                for (int32 Across = 0; Across < ColumnTaps; ++Across)
                {
                    const float Weight = RowShare * ColumnWeight[Column * 3 + Across];
                    const uint8* const Pixel = SourceRow + ColumnFrom[Column * 3 + Across] * 4;
                    Sum[0] += Weight * FSrgbTable::Decode(Srgb, Pixel[0]);
                    Sum[1] += Weight * FSrgbTable::Decode(Srgb, Pixel[1]);
                    Sum[2] += Weight * FSrgbTable::Decode(Srgb, Pixel[2]);
                    Sum[3] += Weight * static_cast<float>(Pixel[3]);
                }
            }
            uint8* const Pixel = Target + (Row * NextWidth + Column) * 4;
            for (int32 Channel = 0; Channel < 3; ++Channel)
            {
                Pixel[Channel] = Srgb != nullptr ? Srgb->Encode(Sum[Channel])
                                                 : static_cast<uint8>(LMathLibrary::Min(Sum[Channel] + 0.5f, 255.0f));
            }
            Pixel[3] = static_cast<uint8>(LMathLibrary::Min(Sum[3] + 0.5f, 255.0f));
        }
    }
}

int32 LImagesLibrary::MakeTaps(int32 Size, int32 NextSize, TArray<int32>& OutFrom, TArray<float>& OutWeight)
{
    // An even side averages 2 pixels, an odd side spreads 3 by coverage, a side of 1 keeps it
    OutFrom.SetNum(NextSize * 3);
    OutWeight.SetNum(NextSize * 3);
    const float Total = static_cast<float>(Size);
    for (int32 Index = 0; Index < NextSize; ++Index)
    {
        const int32 First = LMathLibrary::Min(Index * 2, Size - 1);
        OutFrom[Index * 3] = First;
        OutFrom[Index * 3 + 1] = LMathLibrary::Min(First + 1, Size - 1);
        OutFrom[Index * 3 + 2] = LMathLibrary::Min(First + 2, Size - 1);
        OutWeight[Index * 3] = Size == 1 ? 1.0f : Size % 2 == 0 ? 0.5f
                                                                : static_cast<float>(NextSize - Index) / Total;
        OutWeight[Index * 3 + 1] = Size == 1 ? 0.0f : Size % 2 == 0 ? 0.5f
                                                                    : static_cast<float>(NextSize) / Total;
        OutWeight[Index * 3 + 2] = Size % 2 == 0 || Size == 1 ? 0.0f : static_cast<float>(Index + 1) / Total;
    }
    return Size == 1 ? 1 : Size % 2 == 0 ? 2
                                         : 3;
}

void LImagesLibrary::KeepCoverage(FImage& Image, float Cutoff)
{
    // Keeps a pixel when its stored alpha reaches Kept
    const int32 Kept = LMathLibrary::Clamp(static_cast<int32>(LMathLibrary::Ceil(Cutoff * 255.0f - 1.0e-3f)), 1, 255);
    int32 Reaching[256];
    const int32 FullPixels = Image.Width * Image.Height;
    CountReaching(Image.Pixels.GetData(), FullPixels, Reaching);
    if (Reaching[Kept] == 0 || Reaching[Kept] == FullPixels)
    {
        return;
    }
    const double Coverage = static_cast<double>(Reaching[Kept]) / FullPixels;
    int32 Start = FullPixels * 4;
    for (int32 Level = 1; Level < Image.MipCount; ++Level)
    {
        const int32 Pixels = LMathLibrary::Max(Image.Width >> Level, 1) * LMathLibrary::Max(Image.Height >> Level, 1);
        uint8* const Data = Image.Pixels.GetData() + Start;
        Start += Pixels * 4;
        CountReaching(Data, Pixels, Reaching);

        // Picks the threshold whose pixel share is nearest the full size's as the cutoff
        int32 Threshold = Kept;
        double Nearest = 2.0;
        for (int32 Value = 1; Value < 256; ++Value)
        {
            const double Miss = LMathLibrary::Abs(static_cast<double>(Reaching[Value]) / Pixels - Coverage);
            if (Miss < Nearest)
            {
                Nearest = Miss;
                Threshold = Value;
            }
        }
        if (Threshold == Kept)
        {
            continue;
        }
        const float Scale = static_cast<float>(Kept) / static_cast<float>(Threshold);
        for (int32 Pixel = 0; Pixel < Pixels; ++Pixel)
        {
            uint8& Alpha = Data[Pixel * 4 + 3];
            const int32 Scaled = static_cast<int32>(static_cast<float>(Alpha) * Scale + 0.5f);
            Alpha =
                static_cast<uint8>(Alpha >= Threshold ? LMathLibrary::Clamp(Scaled, Kept, 255) : LMathLibrary::Min(Scaled, Kept - 1));
        }
    }
}

void LImagesLibrary::CountReaching(const uint8* Data, int32 Pixels, int32 (&Reaching)[256])
{
    // How many pixels hold each alpha, then summed from the top down
    for (int32& Count : Reaching)
    {
        Count = 0;
    }
    for (int32 Pixel = 0; Pixel < Pixels; ++Pixel)
    {
        ++Reaching[Data[Pixel * 4 + 3]];
    }
    for (int32 Value = 254; Value >= 0; --Value)
    {
        Reaching[Value] += Reaching[Value + 1];
    }
}

#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"

#include "ProceduralContent/Noise/Libraries/LSeedLibrary.h"

namespace
{
    /** The salts of the two noises that push a field's points about */
    constexpr uint64 WarpSaltX = 0x5741525058ull;
    constexpr uint64 WarpSaltY = 0x5741525059ull;
    constexpr uint64 WarpSaltZ = 0x574152505Aull;

    /** The noise that pushes a warp's points about. It names each value, so new defaults never move a warped field */
    constexpr FNoiseSettings PushSettings = []()
    {
        FNoiseSettings Settings;
        Settings.Type = ENoiseType::Gradient;
        Settings.Fractal = ENoiseFractal::Plain;
        Settings.Octaves = 2;
        Settings.Lacunarity = 2.0f;
        Settings.Gain = 0.5f;
        return Settings;
    }();

    /** 2D gradient noise with unit slopes reaches at most half the square root of 2; this brings it to 1 */
    constexpr float Gradient2DScale = 1.41421356f;

    /** Eight slopes of length 1, evenly around the circle */
    constexpr float Slopes2D[8][2] = {
        {1.0f, 0.0f}, {-1.0f, 0.0f}, {0.0f, 1.0f}, {0.0f, -1.0f},
        {0.70710678f, 0.70710678f}, {-0.70710678f, 0.70710678f}, {0.70710678f, -0.70710678f}, {-0.70710678f, -0.70710678f},
    };

    /** Eases 0 to 1 with no jump in slope or bend at the ends, so the noise has no creases at whole points */
    float Fade(float Value)
    {
        return Value * Value * Value * (Value * (Value * 6.0f - 15.0f) + 10.0f);
    }

    /** The slope that Hash picks, dotted with the offset (X, Y) from its whole point */
    float DotSlope(uint64 Hash, float X, float Y)
    {
        const float* const Slope = Slopes2D[Hash >> 61];
        return Slope[0] * X + Slope[1] * Y;
    }

    /** One of the twelve slopes to the edges of a cube that Hash picks, dotted with the offset (X, Y, Z) */
    float DotSlope(uint64 Hash, float X, float Y, float Z)
    {
        const uint32 Pick = static_cast<uint32>(Hash >> 60);
        const float U = Pick < 8 ? X : Y;
        const float V = Pick < 4 ? Y : (Pick == 12 || Pick == 14 ? X : Z);
        return ((Pick & 1) != 0 ? -U : U) + ((Pick & 2) != 0 ? -V : V);
    }

    /** The seed of the field that Settings draws from the world's seed */
    uint64 GetFieldSeed(const FNoiseSettings& Settings, uint64 Seed)
    {
        return LSeedLibrary::Combine(Seed, static_cast<uint64>(static_cast<uint32>(Settings.Salt)));
    }
}

float LNoiseLibrary::Sample(const FNoiseSettings& Settings, uint64 Seed, FVector2 Point)
{
    const FVector2 Warped = Warp(Settings, Seed, Point);
    return AddOctaves(Settings, GetFieldSeed(Settings, Seed), Warped / LMathLibrary::Max(Settings.Scale, 1.0f));
}

float LNoiseLibrary::Sample(const FNoiseSettings& Settings, uint64 Seed, const FVector& Point)
{
    const FVector Warped = Warp(Settings, Seed, Point);
    return AddOctaves(Settings, GetFieldSeed(Settings, Seed), Warped / LMathLibrary::Max(Settings.Scale, 1.0f));
}

float LNoiseLibrary::Gradient(uint64 Seed, FVector2 Point)
{
    const float FloorX = LMathLibrary::Floor(Point.X);
    const float FloorY = LMathLibrary::Floor(Point.Y);
    const int32 X = static_cast<int32>(FloorX);
    const int32 Y = static_cast<int32>(FloorY);
    const float FromX = Point.X - FloorX;
    const float FromY = Point.Y - FloorY;

    const float Corner00 = DotSlope(LSeedLibrary::Hash(Seed, X, Y), FromX, FromY);
    const float Corner10 = DotSlope(LSeedLibrary::Hash(Seed, X + 1, Y), FromX - 1.0f, FromY);
    const float Corner01 = DotSlope(LSeedLibrary::Hash(Seed, X, Y + 1), FromX, FromY - 1.0f);
    const float Corner11 = DotSlope(LSeedLibrary::Hash(Seed, X + 1, Y + 1), FromX - 1.0f, FromY - 1.0f);

    const float AlongX = Fade(FromX);
    const float Near = LMathLibrary::Lerp(Corner00, Corner10, AlongX);
    const float Far = LMathLibrary::Lerp(Corner01, Corner11, AlongX);
    return LMathLibrary::Clamp(LMathLibrary::Lerp(Near, Far, Fade(FromY)) * Gradient2DScale, -1.0f, 1.0f);
}

float LNoiseLibrary::Gradient(uint64 Seed, const FVector& Point)
{
    const float FloorX = LMathLibrary::Floor(Point.X);
    const float FloorY = LMathLibrary::Floor(Point.Y);
    const float FloorZ = LMathLibrary::Floor(Point.Z);
    const int32 X = static_cast<int32>(FloorX);
    const int32 Y = static_cast<int32>(FloorY);
    const int32 Z = static_cast<int32>(FloorZ);
    const float FromX = Point.X - FloorX;
    const float FromY = Point.Y - FloorY;
    const float FromZ = Point.Z - FloorZ;

    // Each corner of the unit cube around the point, its slope dotted with the way to the point
    float Corners[8];
    for (int32 Corner = 0; Corner < 8; ++Corner)
    {
        const int32 StepX = Corner & 1;
        const int32 StepY = (Corner >> 1) & 1;
        const int32 StepZ = (Corner >> 2) & 1;
        Corners[Corner] = DotSlope(LSeedLibrary::Hash(Seed, X + StepX, Y + StepY, Z + StepZ), FromX - static_cast<float>(StepX),
            FromY - static_cast<float>(StepY), FromZ - static_cast<float>(StepZ));
    }

    const float AlongX = Fade(FromX);
    const float AlongY = Fade(FromY);
    const float Low = LMathLibrary::Lerp(LMathLibrary::Lerp(Corners[0], Corners[1], AlongX), LMathLibrary::Lerp(Corners[2], Corners[3], AlongX), AlongY);
    const float High = LMathLibrary::Lerp(LMathLibrary::Lerp(Corners[4], Corners[5], AlongX), LMathLibrary::Lerp(Corners[6], Corners[7], AlongX), AlongY);
    return LMathLibrary::Clamp(LMathLibrary::Lerp(Low, High, Fade(FromZ)), -1.0f, 1.0f);
}

FCellularSample LNoiseLibrary::Cellular(uint64 Seed, FVector2 Point)
{
    const int32 X = static_cast<int32>(LMathLibrary::Floor(Point.X));
    const int32 Y = static_cast<int32>(LMathLibrary::Floor(Point.Y));
    float Nearest = 1.0e9f;
    float Second = 1.0e9f;
    FCellularSample Sample;
    for (int32 OffsetY = -1; OffsetY <= 1; ++OffsetY)
    {
        for (int32 OffsetX = -1; OffsetX <= 1; ++OffsetX)
        {
            const int32 CellX = X + OffsetX;
            const int32 CellY = Y + OffsetY;
            const uint64 Hash = LSeedLibrary::Hash(Seed, CellX, CellY);
            const FVector2 Scattered = FVector2(static_cast<float>(CellX) + LSeedLibrary::ToFraction(Hash),
                static_cast<float>(CellY) + LSeedLibrary::ToFraction(LSeedLibrary::Mix(Hash)));
            const float Distance = FVector2::DistanceSquared(Point, Scattered);
            if (Distance < Nearest)
            {
                Second = Nearest;
                Nearest = Distance;
                Sample.Cell = Hash;
                Sample.Point = FVector(Scattered.X, Scattered.Y, 0.0f);
            }
            else if (Distance < Second)
            {
                Second = Distance;
            }
        }
    }
    Sample.Nearest = LMathLibrary::Sqrt(Nearest);
    Sample.Second = LMathLibrary::Sqrt(Second);
    return Sample;
}

FCellularSample LNoiseLibrary::Cellular(uint64 Seed, const FVector& Point)
{
    const int32 X = static_cast<int32>(LMathLibrary::Floor(Point.X));
    const int32 Y = static_cast<int32>(LMathLibrary::Floor(Point.Y));
    const int32 Z = static_cast<int32>(LMathLibrary::Floor(Point.Z));
    float Nearest = 1.0e9f;
    float Second = 1.0e9f;
    FCellularSample Sample;
    for (int32 OffsetZ = -1; OffsetZ <= 1; ++OffsetZ)
    {
        for (int32 OffsetY = -1; OffsetY <= 1; ++OffsetY)
        {
            for (int32 OffsetX = -1; OffsetX <= 1; ++OffsetX)
            {
                const int32 CellX = X + OffsetX;
                const int32 CellY = Y + OffsetY;
                const int32 CellZ = Z + OffsetZ;
                const uint64 Hash = LSeedLibrary::Hash(Seed, CellX, CellY, CellZ);
                const uint64 Second64 = LSeedLibrary::Mix(Hash);
                const FVector Scattered = FVector(static_cast<float>(CellX) + LSeedLibrary::ToFraction(Hash),
                    static_cast<float>(CellY) + LSeedLibrary::ToFraction(Second64),
                    static_cast<float>(CellZ) + LSeedLibrary::ToFraction(LSeedLibrary::Mix(Second64)));
                const FVector Offset = Scattered - Point;
                const float Distance = FVector::DotProduct(Offset, Offset);
                if (Distance < Nearest)
                {
                    Second = Nearest;
                    Nearest = Distance;
                    Sample.Cell = Hash;
                    Sample.Point = Scattered;
                }
                else if (Distance < Second)
                {
                    Second = Distance;
                }
            }
        }
    }
    Sample.Nearest = LMathLibrary::Sqrt(Nearest);
    Sample.Second = LMathLibrary::Sqrt(Second);
    return Sample;
}

FVector2 LNoiseLibrary::Warp(const FNoiseSettings& Settings, uint64 Seed, FVector2 Point)
{
    if (Settings.WarpStrength <= 0.0f)
    {
        return Point;
    }
    const uint64 FieldSeed = GetFieldSeed(Settings, Seed);
    const FVector2 Lumps = Point / LMathLibrary::Max(Settings.WarpScale, 1.0f);
    const FVector2 Push = FVector2(AddOctaves(PushSettings, LSeedLibrary::Combine(FieldSeed, WarpSaltX), Lumps),
        AddOctaves(PushSettings, LSeedLibrary::Combine(FieldSeed, WarpSaltY), Lumps));
    return Point + Push * Settings.WarpStrength;
}

FVector LNoiseLibrary::Warp(const FNoiseSettings& Settings, uint64 Seed, const FVector& Point)
{
    if (Settings.WarpStrength <= 0.0f)
    {
        return Point;
    }
    const uint64 FieldSeed = GetFieldSeed(Settings, Seed);
    const FVector Lumps = Point / LMathLibrary::Max(Settings.WarpScale, 1.0f);
    const FVector Push = FVector(AddOctaves(PushSettings, LSeedLibrary::Combine(FieldSeed, WarpSaltX), Lumps),
        AddOctaves(PushSettings, LSeedLibrary::Combine(FieldSeed, WarpSaltY), Lumps),
        AddOctaves(PushSettings, LSeedLibrary::Combine(FieldSeed, WarpSaltZ), Lumps));
    return Point + Push * Settings.WarpStrength;
}

template <typename PointType>
float LNoiseLibrary::DrawOctave(ENoiseType Type, uint64 Seed, const PointType& Point)
{
    switch (Type)
    {
    case ENoiseType::Cellular:
        return LMathLibrary::Clamp(Cellular(Seed, Point).Nearest * 2.0f - 1.0f, -1.0f, 1.0f);
    case ENoiseType::CellEdges:
    {
        const FCellularSample Cells = Cellular(Seed, Point);
        return LMathLibrary::Clamp((Cells.Second - Cells.Nearest) * 2.0f - 1.0f, -1.0f, 1.0f);
    }
    case ENoiseType::Gradient:
    default:
        return Gradient(Seed, Point);
    }
}

template <typename PointType>
float LNoiseLibrary::AddOctaves(const FNoiseSettings& Settings, uint64 Seed, const PointType& Point)
{
    float Sum = 0.0f;
    float Amplitude = 1.0f;
    float Total = 0.0f;
    PointType Lumps = Point;
    const int32 Octaves = LMathLibrary::Clamp(Settings.Octaves, 1, 12);
    for (int32 Octave = 0; Octave < Octaves; ++Octave)
    {
        // Each octave has its own seed, so the octaves do not all pass through 0 at the origin
        const float Noise = DrawOctave(Settings.Type, LSeedLibrary::Combine(Seed, static_cast<uint64>(Octave)), Lumps);
        float Value = Noise;
        if (Settings.Fractal == ENoiseFractal::Ridged)
        {
            const float Crest = 1.0f - LMathLibrary::Abs(Noise);
            Value = Crest * Crest * 2.0f - 1.0f;
        }
        else if (Settings.Fractal == ENoiseFractal::Billow)
        {
            Value = LMathLibrary::Abs(Noise) * 2.0f - 1.0f;
        }
        Sum += Value * Amplitude;
        Total += Amplitude;
        Amplitude *= Settings.Gain;
        Lumps = Lumps * Settings.Lacunarity;
    }
    return LMathLibrary::Clamp(Sum / LMathLibrary::Max(Total, LMathLibrary::SmallNumber), -1.0f, 1.0f);
}

#include "Noise/Library/FNoise.h"
#include "Noise/Library/FSeed.h"

#include <doctest/doctest.h>

TEST_CASE("Noise gives the same value for the same seed and point, and another for another seed")
{
    const FNoiseSettings Settings;
    const FVector2 Point = FVector2(12345.0f, -6789.0f);
    CHECK(FNoise::Sample(Settings, 7, Point) == FNoise::Sample(Settings, 7, Point));
    CHECK(FNoise::Sample(Settings, 7, Point) != FNoise::Sample(Settings, 8, Point));
    CHECK(FNoise::Gradient(3, FVector(1.5f, 2.25f, -0.75f)) == FNoise::Gradient(3, FVector(1.5f, 2.25f, -0.75f)));

    // Gradient noise is 0 at whole points and changes smoothly between them
    CHECK(FNoise::Gradient(3, FVector2(4.0f, -2.0f)) == 0.0f);
    CHECK(FMath::Abs(FNoise::Gradient(3, FVector2(4.5f, 0.5f)) - FNoise::Gradient(3, FVector2(4.501f, 0.5f))) < 0.01f);
}

TEST_CASE("Every kind and fractal of noise stays from -1 to 1 and uses much of that range")
{
    for (const ENoiseType Type : {ENoiseType::Gradient, ENoiseType::Cellular, ENoiseType::CellEdges})
    {
        for (const ENoiseFractal Fractal : {ENoiseFractal::Plain, ENoiseFractal::Ridged, ENoiseFractal::Billow})
        {
            FNoiseSettings Settings;
            Settings.Type = Type;
            Settings.Fractal = Fractal;
            Settings.Scale = 1000.0f;
            Settings.WarpStrength = 300.0f;
            float Low = 1.0f;
            float High = -1.0f;
            for (int32 Index = 0; Index < 4000; ++Index)
            {
                const FVector2 Point = FVector2(static_cast<float>(Index % 63) * 137.0f, static_cast<float>(Index / 63) * 151.0f);
                const float Value = FNoise::Sample(Settings, 99, Point);
                Low = FMath::Min(Low, Value);
                High = FMath::Max(High, Value);
                const float Space = FNoise::Sample(Settings, 99, FVector(Point.X, Point.Y, Point.X * 0.5f));
                REQUIRE(Space >= -1.0f);
                REQUIRE(Space <= 1.0f);
            }
            CHECK(Low >= -1.0f);
            CHECK(High <= 1.0f);
            CHECK(High - Low > 0.6f);
        }
    }
}

TEST_CASE("Fields of one seed with different salts share nothing, and the same salt is the same field")
{
    FNoiseSettings Height;
    Height.Salt = 1;
    FNoiseSettings Wetness = Height;
    Wetness.Salt = 2;
    int32 Same = 0;
    double Product = 0.0;
    for (int32 Index = 0; Index < 500; ++Index)
    {
        const FVector2 Point = FVector2(static_cast<float>(Index) * 3170.0f, static_cast<float>(Index % 17) * 2900.0f);
        const float A = FNoise::Sample(Height, 5, Point);
        const float B = FNoise::Sample(Wetness, 5, Point);
        Same += A == FNoise::Sample(Height, 5, Point) ? 1 : 0;
        Product += static_cast<double>(A) * B;
    }
    CHECK(Same == 500);

    // Unrelated fields hardly agree: their mean product stays near 0
    CHECK(FMath::Abs(Product / 500.0) < 0.05);
}

TEST_CASE("Cellular noise finds the nearest point before the second, the same cell near the point, and the scale is the cell size")
{
    for (int32 Index = 0; Index < 200; ++Index)
    {
        const FVector2 Point = FVector2(static_cast<float>(Index) * 0.37f, static_cast<float>(Index) * -0.21f);
        const FCellularSample Sample = FNoise::Cellular(11, Point);
        REQUIRE(Sample.Nearest <= Sample.Second);
        REQUIRE(Sample.Nearest < 1.5f);

        // The point it found is its own nearest, in the same cell
        const FCellularSample AtPoint = FNoise::Cellular(11, FVector2(Sample.Point.X, Sample.Point.Y));
        CHECK(AtPoint.Nearest == doctest::Approx(0.0f).epsilon(0.0001));
        CHECK(AtPoint.Cell == Sample.Cell);
    }
    const FCellularSample Space = FNoise::Cellular(11, FVector(0.5f, 1.5f, 2.5f));
    CHECK(Space.Nearest <= Space.Second);
}

TEST_CASE("A warp moves points before the field draws, and changes nothing without strength")
{
    FNoiseSettings Settings;
    const FVector2 Point = FVector2(500.0f, 700.0f);
    CHECK(FNoise::Warp(Settings, 1, Point) == Point);
    Settings.WarpStrength = 1000.0f;
    const FVector2 Moved = FNoise::Warp(Settings, 1, Point);
    CHECK(Moved != Point);
    CHECK(FVector2::Distance(Moved, Point) <= 1000.0f * 1.42f);
    CHECK(FNoise::Warp(Settings, 1, Point) == Moved);

    // Only its strength, scale and salt shape the push, which is two plain octaves of gradient noise along each axis
    FNoiseSettings Other = Settings;
    Other.Type = ENoiseType::Cellular;
    Other.Fractal = ENoiseFractal::Ridged;
    Other.Octaves = 7;
    Other.Lacunarity = 3.0f;
    Other.Gain = 0.9f;
    CHECK(FNoise::Warp(Other, 1, Point) == Moved);
    const uint64 PushSeed = FSeed::Combine(FSeed::Combine(1, 0), 0x5741525058ull);
    const FVector2 Lumps = Point / Settings.WarpScale;
    const float Push = (FNoise::Gradient(FSeed::Combine(PushSeed, 0), Lumps) + FNoise::Gradient(FSeed::Combine(PushSeed, 1), Lumps * 2.0f) * 0.5f) / 1.5f;
    CHECK(Moved.X == Point.X + Push * Settings.WarpStrength);
    const FVector Space = FVector(500.0f, 700.0f, 900.0f);
    CHECK(FNoise::Warp(Other, 1, Space) == FNoise::Warp(Settings, 1, Space));
}

TEST_CASE("Seeds mix names and places into numbers that look random, and weighted picks follow their weights")
{
    CHECK(FSeed::Combine(1, "Rivers") == FSeed::Combine(1, "Rivers"));
    CHECK(FSeed::Combine(1, "Rivers") != FSeed::Combine(1, "Roads"));
    CHECK(FSeed::Combine(1, "Rivers") != FSeed::Combine(2, "Rivers"));
    CHECK(FSeed::Hash(1, 2, 3) != FSeed::Hash(1, 3, 2));
    CHECK(FSeed::Hash(1, 2, 3, 4) != FSeed::Hash(1, 2, 3, 5));

    // The numbers never change, as every world made from a seed would change with them
    CHECK(FSeed::Combine(1, "Rivers") == 0x32567F40B5EFAC6Full);
    CHECK(FSeed::Combine(1, 2) == 0xF893A2EEFB32555Eull);
    CHECK(FSeed::Hash(1, -2, 3) == 0xE402455AB239F644ull);
    CHECK(FSeed::Hash(1, -2, 3, -4) == 0xACBD01F27DFC4C31ull);

    const float Weights[] = {1.0f, 0.0f, 3.0f};
    int32 Counts[3] = {0, 0, 0};
    for (int32 Index = 0; Index < 4000; ++Index)
    {
        const uint64 Hash = FSeed::Hash(9, Index, 0);
        const float Fraction = FSeed::ToFraction(Hash);
        REQUIRE(Fraction >= 0.0f);
        REQUIRE(Fraction < 1.0f);
        ++Counts[FSeed::PickWeighted(Hash, Weights)];
    }
    CHECK(Counts[1] == 0);
    CHECK(Counts[2] > Counts[0] * 2);
    CHECK(Counts[2] < Counts[0] * 4);
    const float None[] = {0.0f, 0.0f};
    CHECK(FSeed::PickWeighted(5, None) == IndexNone);
}

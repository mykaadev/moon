#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "AssetsTestHelpers.h"

TEST_CASE("A cut-out's smaller sizes keep the share of pixels its cutoff keeps")
{
    // Sparse leaves: three pixels in ten opaque, scattered, the rest clear
    static constexpr int32 Side = 64;
    FImage Leaves;
    Leaves.Width = Side;
    Leaves.Height = Side;
    Leaves.Pixels.SetNum(Side * Side * 4);
    uint32 Seed = 12345u;
    for (int32 Pixel = 0; Pixel < Side * Side; ++Pixel)
    {
        Seed = Seed * 1664525u + 1013904223u;
        Leaves.Pixels[Pixel * 4 + 1] = 200;
        Leaves.Pixels[Pixel * 4 + 3] = (Seed >> 16) % 10 < 3 ? 255 : 0;
    }
    FImage Plain = Leaves;
    REQUIRE(LImagesLibrary::MakeMips(Leaves, 0.5f).IsOk());
    REQUIRE(LImagesLibrary::MakeMips(Plain).IsOk());
    REQUIRE(Leaves.MipCount == Plain.MipCount);

    // The share of each size's pixels whose alpha reaches half
    const auto GetCoverage = [](const FImage& Image, int32 Level)
    {
        const int64 Start = LImagesLibrary::GetByteCount(Image.Width, Image.Height, Level);
        const int32 Pixels = LMathLibrary::Max(Image.Width >> Level, 1) * LMathLibrary::Max(Image.Height >> Level, 1);
        int32 Kept = 0;
        for (int32 Pixel = 0; Pixel < Pixels; ++Pixel)
        {
            Kept += Image.Pixels[static_cast<int32>(Start) + Pixel * 4 + 3] >= 128 ? 1 : 0;
        }
        return static_cast<float>(Kept) / static_cast<float>(Pixels);
    };
    const float Full = GetCoverage(Leaves, 0);
    CHECK(Full == doctest::Approx(0.3f).epsilon(0.1));

    // Scaled, each size up to 8x8 keeps nearly the full share of leaves
    CHECK(GetCoverage(Plain, 3) < 0.1f);
    for (int32 Level = 1; Level <= 3; ++Level)
    {
        CHECK(GetCoverage(Leaves, Level) == doctest::Approx(Full).epsilon(0.15));
    }

    // Only alpha changes, and the full size not at all
    for (int32 Index = 0; Index < Leaves.Pixels.Num(); ++Index)
    {
        if (Index % 4 != 3 || Index < Side * Side * 4)
        {
            CHECK(Leaves.Pixels[Index] == Plain.Pixels[Index]);
        }
    }

    // An image with every pixel kept, or none, is left as averaged
    FImage Solid;
    Solid.Width = 4;
    Solid.Height = 4;
    Solid.Pixels.SetNum(4 * 4 * 4);
    for (uint8& Byte : Solid.Pixels)
    {
        Byte = 255;
    }
    REQUIRE(LImagesLibrary::MakeMips(Solid, 0.5f).IsOk());
    REQUIRE(Solid.MipCount == 3);
    CHECK(Solid.Pixels.ContainsByPredicate([](uint8 Byte)
    {
        return Byte != 255;
    }) == false);
}

TEST_CASE("Smaller sizes average in linear light for sRGB images, and as stored otherwise")
{
    // Two white and two black pixels; alpha 255 and 0
    FImage Image;
    Image.Width = 2;
    Image.Height = 2;
    Image.Pixels = {255, 255, 255, 255, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 255, 0};
    FImage Linear = Image;
    Image.bSrgb = true;
    REQUIRE(LImagesLibrary::MakeMips(Image).IsOk());
    REQUIRE(LImagesLibrary::MakeMips(Linear).IsOk());
    REQUIRE(Image.MipCount == 2);
    REQUIRE(Image.Pixels.Num() == (4 + 1) * 4);

    // Half the light is 188 in sRGB, and 128 as stored; alpha is averaged as stored either way
    CHECK(Image.Pixels[16] == 188);
    CHECK(Image.Pixels[19] == 128);
    CHECK(Linear.Pixels[16] == 128);
    CHECK(Linear.Pixels[19] == 128);

    // An odd side weighs its pixels by their overlap, so 3x1 averages all three
    FImage Odd;
    Odd.Width = 3;
    Odd.Height = 1;
    Odd.Pixels = {200, 0, 0, 255, 100, 0, 0, 255, 0, 0, 0, 255};
    REQUIRE(LImagesLibrary::MakeMips(Odd).IsOk());
    REQUIRE(Odd.MipCount == 2);
    CHECK(Odd.Pixels[12] == 100);

    // 5x1 becomes 2x1: two fifths, two fifths and one fifth from each end
    FImage Five;
    Five.Width = 5;
    Five.Height = 1;
    Five.Pixels = {250, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100, 0, 0, 0};
    REQUIRE(LImagesLibrary::MakeMips(Five).IsOk());
    REQUIRE(Five.Pixels.Num() == (5 + 2 + 1) * 4);
    CHECK(Five.Pixels[20] == 100);
    CHECK(Five.Pixels[24] == 40);
}

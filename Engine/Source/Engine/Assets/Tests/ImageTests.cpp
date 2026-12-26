#include "Assets/Images/Libraries/LImageFileLibrary.h"
#include "Assets/Images/Libraries/LImagesLibrary.h"
#include "AssetsTestHelpers.h"

TEST_CASE("An image has one size for each halving down to 1x1")
{
    CHECK(LImagesLibrary::GetMipCount(1, 1) == 1);
    CHECK(LImagesLibrary::GetMipCount(3, 1) == 2);
    CHECK(LImagesLibrary::GetMipCount(1024, 512) == 11);
    CHECK(LImagesLibrary::GetMipCount(5, 7) == 3);

    // 4x2, then 2x1, then 1x1, four bytes a pixel
    CHECK(LImagesLibrary::GetByteCount(4, 2, 1) == 32);
    CHECK(LImagesLibrary::GetByteCount(4, 2, 3) == 32 + 8 + 4);
    CHECK(LImagesLibrary::GetByteCount(65536, 65536, 1) == 17179869184LL);

    // BC7 uses 16 bytes per 4x4 block, and one whole block for smaller sizes
    CHECK(LImagesLibrary::GetByteCount(8, 8, 1, EImageFormat::Bc7) == 64);
    CHECK(LImagesLibrary::GetByteCount(8, 8, 4, EImageFormat::Bc7) == 64 + 16 + 16 + 16);
    CHECK(LImagesLibrary::GetByteCount(5, 3, 1, EImageFormat::Bc7) == 2 * 16);
    CHECK(LImagesLibrary::GetByteCount(1024, 1024, 1, EImageFormat::Bc7) * 4 == LImagesLibrary::GetByteCount(1024, 1024, 1));
}

TEST_CASE("Work on pixels refuses blocks")
{
    const MTemporaryDirectory Directory;
    FImage Blocks;
    Blocks.Width = 4;
    Blocks.Height = 4;
    Blocks.Format = EImageFormat::Bc7;
    Blocks.Pixels.SetNum(16);
    CHECK(LImagesLibrary::MakeMips(Blocks).IsError());
    CHECK(Blocks.MipCount == 1);
    CHECK(LImageFileLibrary::SavePng(LPathLibrary::Combine(Directory.GetPath(), "Blocks.png"), Blocks).IsError());
    CHECK(!LFileSystemLibrary::Exists(LPathLibrary::Combine(Directory.GetPath(), "Blocks.png")));
}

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

TEST_CASE("Averaging an sRGB value with itself gives the same value back")
{
    for (int32 Value = 0; Value < 256; ++Value)
    {
        const uint8 Stored = static_cast<uint8>(Value);
        FImage Image;
        Image.Width = 2;
        Image.Height = 1;
        Image.bSrgb = true;
        Image.Pixels = {Stored, Stored, Stored, 255, Stored, Stored, Stored, 255};
        REQUIRE(LImagesLibrary::MakeMips(Image).IsOk());
        CHECK(Image.Pixels[8] == Stored);
    }
}

TEST_CASE("A 16-bit gray PNG keeps its 16 bits, and a PNG saves and loads again")
{
    static constexpr uint8 Gray[] = {
#embed "Data/Gray16.png"
    };
    const MTemporaryDirectory Directory;
    const FString GrayPath = LPathLibrary::Combine(Directory.GetPath(), "Gray16.png");
    REQUIRE(LFileSystemLibrary::WriteBinaryFile(GrayPath, Gray).IsOk());
    const TResult<FGrayImage> Heights = LImageFileLibrary::LoadGray(GrayPath);
    REQUIRE(Heights.IsOk());
    CHECK(Heights->Width == 2);
    CHECK(Heights->Height == 1);
    REQUIRE(Heights->Pixels.Num() == 2);
    CHECK(Heights->Pixels[0] == 40000);
    CHECK(Heights->Pixels[1] == 1000);

    FImage Saved;
    Saved.Width = 2;
    Saved.Height = 1;
    Saved.Pixels = {10, 20, 30, 255, 40, 50, 60, 128};
    const FString SavedPath = LPathLibrary::Combine(Directory.GetPath(), "Saved.png");
    REQUIRE(LImageFileLibrary::SavePng(SavedPath, Saved).IsOk());
    const TResult<FImage> Loaded = LImageFileLibrary::Load(SavedPath);
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->Width == 2);
    CHECK(Loaded->Pixels == Saved.Pixels);

    // Bytes that are no image are an error
    const uint8 Junk[] = {1, 2, 3, 4};
    CHECK(LImageFileLibrary::Decode(Junk, "Junk").IsError());
}

TEST_CASE("Cropping keeps the pixels of the area inside the image")
{
    // A 3x2 image whose pixels count up in their red channel
    FImage Image;
    Image.Width = 3;
    Image.Height = 2;
    for (int32 Index = 0; Index < 6; ++Index)
    {
        Image.Pixels.Append(TArray<uint8>{static_cast<uint8>(Index), 0, 0, 255});
    }

    const TResult<FImage> Middle = LImagesLibrary::Crop(Image, 1, 0, 1, 2);
    REQUIRE(Middle.IsOk());
    CHECK(Middle->Width == 1);
    CHECK(Middle->Height == 2);
    CHECK(Middle->Pixels[0] == 1);
    CHECK(Middle->Pixels[4] == 4);

    // The part past the edge is left out, and an area beside the image fails
    const TResult<FImage> Corner = LImagesLibrary::Crop(Image, 2, 1, 5, 5);
    REQUIRE(Corner.IsOk());
    CHECK(Corner->Width == 1);
    CHECK(Corner->Pixels[0] == 5);
    CHECK(LImagesLibrary::Crop(Image, 3, 0, 2, 2).IsError());
}

TEST_CASE("An image is made smaller by averages, keeps its shape, and is never made larger")
{
    // Left half black, right half white
    FImage Image;
    Image.Width = 90;
    Image.Height = 30;
    Image.Pixels.SetNum(90 * 30 * 4);
    for (int32 Pixel = 0; Pixel < 90 * 30; ++Pixel)
    {
        for (int32 Channel = 0; Channel < 4; ++Channel)
        {
            Image.Pixels[Pixel * 4 + Channel] = Channel == 3 || Pixel % 90 >= 45 ? 255 : 0;
        }
    }
    const TResult<FImage> Small = LImagesLibrary::Shrink(Image, 9);
    REQUIRE(Small.IsOk());
    CHECK(Small->Width == 9);
    CHECK(Small->Height == 3);
    REQUIRE(Small->Pixels.Num() == 9 * 3 * 4);
    CHECK(Small->Pixels[0] == 0);
    CHECK(Small->Pixels[4 * 4] == 128);
    CHECK(Small->Pixels[8 * 4] == 255);
    CHECK(Small->Pixels[3] == 255);
    const TResult<FImage> Same = LImagesLibrary::Shrink(Image, 1000);
    REQUIRE(Same.IsOk());
    CHECK(Same->Width == 90);

    // A PNG in memory reads back as it was
    const TResult<TArray<uint8>> Png = LImageFileLibrary::EncodePng(*Small);
    REQUIRE(Png.IsOk());
    const TResult<FImage> Read = LImageFileLibrary::Decode(*Png, "Small");
    REQUIRE(Read.IsOk());
    CHECK(Read->Pixels == Small->Pixels);
    CHECK(LImageFileLibrary::EncodePng(FImage()).IsError());
}

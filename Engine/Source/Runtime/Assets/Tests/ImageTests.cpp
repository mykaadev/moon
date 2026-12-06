#include "AssetsTestHelpers.h"
#include "Images/Library/FImageFile.h"
#include "Images/Library/FImages.h"

TEST_CASE("An image has one size for each halving down to 1x1")
{
    CHECK(FImages::GetMipCount(1, 1) == 1);
    CHECK(FImages::GetMipCount(3, 1) == 2);
    CHECK(FImages::GetMipCount(1024, 512) == 11);
    CHECK(FImages::GetMipCount(5, 7) == 3);

    // 4x2, then 2x1, then 1x1, four bytes a pixel
    CHECK(FImages::GetByteCount(4, 2, 1) == 32);
    CHECK(FImages::GetByteCount(4, 2, 3) == 32 + 8 + 4);
    CHECK(FImages::GetByteCount(65536, 65536, 1) == 17179869184LL);

    // BC7 keeps 16 bytes for each block of 4x4 pixels, and a whole block for a size smaller than one:
    // 8x8 is 4 blocks, then 4x4, 2x2 and 1x1 take one block each
    CHECK(FImages::GetByteCount(8, 8, 1, EImageFormat::Bc7) == 64);
    CHECK(FImages::GetByteCount(8, 8, 4, EImageFormat::Bc7) == 64 + 16 + 16 + 16);
    CHECK(FImages::GetByteCount(5, 3, 1, EImageFormat::Bc7) == 2 * 16);
    CHECK(FImages::GetByteCount(1024, 1024, 1, EImageFormat::Bc7) * 4 == FImages::GetByteCount(1024, 1024, 1));
}

TEST_CASE("Work on pixels refuses blocks")
{
    const MTemporaryDirectory Directory;
    FImage Blocks{.Width = 4, .Height = 4, .Format = EImageFormat::Bc7};
    Blocks.Pixels.SetNum(16);
    CHECK(FImages::MakeMips(Blocks).IsError());
    CHECK(Blocks.MipCount == 1);
    CHECK(FImageFile::SavePng(FPath::Combine(Directory.GetPath(), "Blocks.png"), Blocks).IsError());
    CHECK(!FFileSystem::Exists(FPath::Combine(Directory.GetPath(), "Blocks.png")));
}

TEST_CASE("Smaller sizes average in linear light for sRGB images, and as stored otherwise")
{
    // Two white and two black pixels; alpha 255 and 0
    FImage Image{.Width = 2, .Height = 2, .Pixels = {255, 255, 255, 255, 0, 0, 0, 0, 0, 0, 0, 255, 255, 255, 255, 0}};
    FImage Linear = Image;
    Image.bSrgb = true;
    REQUIRE(FImages::MakeMips(Image).IsOk());
    REQUIRE(FImages::MakeMips(Linear).IsOk());
    REQUIRE(Image.MipCount == 2);
    REQUIRE(Image.Pixels.Num() == (4 + 1) * 4);

    // Half the light is 188 in sRGB, and 128 as stored; alpha is averaged as stored either way
    CHECK(Image.Pixels[16] == 188);
    CHECK(Image.Pixels[19] == 128);
    CHECK(Linear.Pixels[16] == 128);
    CHECK(Linear.Pixels[19] == 128);

    // An odd side weighs its three pixels by how much of each lies under the smaller pixel, so the
    // last column counts: 3x1 gives the average of all three
    FImage Odd{.Width = 3, .Height = 1, .Pixels = {200, 0, 0, 255, 100, 0, 0, 255, 0, 0, 0, 255}};
    REQUIRE(FImages::MakeMips(Odd).IsOk());
    REQUIRE(Odd.MipCount == 2);
    CHECK(Odd.Pixels[12] == 100);

    // 5x1 becomes 2x1: two fifths, two fifths and one fifth from each end
    FImage Five{.Width = 5, .Height = 1, .Pixels = {250, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 0, 100, 0, 0, 0}};
    REQUIRE(FImages::MakeMips(Five).IsOk());
    REQUIRE(Five.Pixels.Num() == (5 + 2 + 1) * 4);
    CHECK(Five.Pixels[20] == 100);
    CHECK(Five.Pixels[24] == 40);
}

TEST_CASE("Averaging an sRGB value with itself gives the same value back")
{
    for (int32 Value = 0; Value < 256; ++Value)
    {
        const uint8 Stored = static_cast<uint8>(Value);
        FImage Image{.Width = 2, .Height = 1, .bSrgb = true, .Pixels = {Stored, Stored, Stored, 255, Stored, Stored, Stored, 255}};
        REQUIRE(FImages::MakeMips(Image).IsOk());
        CHECK(Image.Pixels[8] == Stored);
    }
}

TEST_CASE("A 16-bit gray PNG keeps its 16 bits, and a PNG saves and loads again")
{
    static constexpr uint8 Gray[] = {
#embed "Data/Gray16.png"
    };
    const MTemporaryDirectory Directory;
    const FString GrayPath = FPath::Combine(Directory.GetPath(), "Gray16.png");
    REQUIRE(FFileSystem::WriteBinaryFile(GrayPath, Gray).IsOk());
    const TResult<FGrayImage> Heights = FImageFile::LoadGray(GrayPath);
    REQUIRE(Heights.IsOk());
    CHECK(Heights->Width == 2);
    CHECK(Heights->Height == 1);
    REQUIRE(Heights->Pixels.Num() == 2);
    CHECK(Heights->Pixels[0] == 40000);
    CHECK(Heights->Pixels[1] == 1000);

    const FImage Saved{.Width = 2, .Height = 1, .Pixels = {10, 20, 30, 255, 40, 50, 60, 128}};
    const FString SavedPath = FPath::Combine(Directory.GetPath(), "Saved.png");
    REQUIRE(FImageFile::SavePng(SavedPath, Saved).IsOk());
    const TResult<FImage> Loaded = FImageFile::Load(SavedPath);
    REQUIRE(Loaded.IsOk());
    CHECK(Loaded->Width == 2);
    CHECK(Loaded->Pixels == Saved.Pixels);

    // Bytes that are no image are an error
    const uint8 Junk[] = {1, 2, 3, 4};
    CHECK(FImageFile::Decode(Junk, "Junk").IsError());
}


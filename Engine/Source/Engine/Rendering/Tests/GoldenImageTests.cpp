#include "Rendering/Library/FGoldenImages.h"

#include <doctest/doctest.h>

// Builds the images the golden image tests compare
class FGoldenImageTestLibrary final
{
public: // Functions
    FGoldenImageTestLibrary() = delete;

    /** A Width by Height image of one color */
    static FImage MakeImage(int32 Width, int32 Height, uint8 Red, uint8 Green, uint8 Blue)
    {
        FImage Image;
        Image.Width = Width;
        Image.Height = Height;
        for (int32 Pixel = 0; Pixel < Width * Height; ++Pixel)
        {
            Image.Pixels.Add(Red);
            Image.Pixels.Add(Green);
            Image.Pixels.Add(Blue);
            Image.Pixels.Add(255);
        }
        return Image;
    }
};

TEST_CASE("FGoldenImages::Parse reads a test and places its picture beside the file")
{
    const TResult<FGoldenImage> Golden = FGoldenImages::Parse(R"([Golden]
Scene = "6f1c2a4e-0b7d-4c3e-9a51-2d8e7f60b913"
Frames = 12
Width = 320
Height = 200
Exec = "show exposure"
Arguments = "-Play -Seed=1"
Tolerance = 4
MaxDifferentPercent = 1.5
)",
        "Tests/Golden/GrayCard.toml");
    REQUIRE(Golden.IsOk());
    CHECK(Golden->Name == "GrayCard");
    CHECK(Golden->ReferencePath.EndsWith("GrayCard.png"));
    CHECK(Golden->Frames == 12);
    CHECK(Golden->Width == 320);
    CHECK(Golden->Height == 200);
    CHECK(Golden->Exec == "show exposure");
    CHECK(Golden->Arguments == "-Play -Seed=1");
    CHECK(Golden->Tolerance == 4);
    CHECK(Golden->MaxDifferentPercent == doctest::Approx(1.5f));
}

TEST_CASE("FGoldenImages::Parse refuses a test without a scene, or with an unknown key")
{
    CHECK(FGoldenImages::Parse("[Golden]\nFrames = 10\n", "NoScene.toml").IsError());
    CHECK(FGoldenImages::Parse("[Golden]\nScene = \"6f1c2a4e-0b7d-4c3e-9a51-2d8e7f60b913\"\nFrame = 10\n", "Typo.toml")
            .IsError());
}

TEST_CASE("FGoldenImages::Parse reads probes, and refuses one outside the picture")
{
    const TResult<FGoldenImage> Golden = FGoldenImages::Parse(R"([Golden]
Scene = "6f1c2a4e-0b7d-4c3e-9a51-2d8e7f60b913"
Width = 320
Height = 200
Probes = [{Pixel = [10, 20], Nits = 915.5}, {Pixel = [300, 190], Nits = 0.0}]
ProbeTolerance = 1.5
)",
        "Tests/Golden/Cards.toml");
    REQUIRE(Golden.IsOk());
    REQUIRE(Golden->Probes.Num() == 2);
    CHECK(Golden->Probes[0].Pixel.X == 10.0f);
    CHECK(Golden->Probes[0].Pixel.Y == 20.0f);
    CHECK(Golden->Probes[0].Nits == doctest::Approx(915.5f));
    CHECK(Golden->Probes[1].Nits == 0.0f);
    CHECK(Golden->ProbeTolerance == doctest::Approx(1.5f));

    CHECK(FGoldenImages::Parse("[Golden]\nScene = \"6f1c2a4e-0b7d-4c3e-9a51-2d8e7f60b913\"\nWidth = 320\nHeight = "
                               "200\nProbes = [{Pixel = [320, 0], Nits = 1.0}]\n",
        "Outside.toml")
            .IsError());
    CHECK(FGoldenImages::Parse(
        "[Golden]\nScene = \"6f1c2a4e-0b7d-4c3e-9a51-2d8e7f60b913\"\nProbes = [{Pixel = [1, 1]}]\n", "NoNits.toml")
            .IsError());
}

TEST_CASE("FGoldenImages::Compare counts only the pixels past the tolerance")
{
    const FImage Reference = FGoldenImageTestLibrary::MakeImage(10, 10, 100, 100, 100);
    FImage Actual = FGoldenImageTestLibrary::MakeImage(10, 10, 104, 97, 100);

    // Two pixels of a hundred far off: 2% differ
    Actual.Pixels[0] = 200;
    Actual.Pixels[4 * 55 + 2] = 0;
    const TResult<FImageComparison> Loose = FGoldenImages::Compare(Actual, Reference, 6, 5.0f);
    REQUIRE(Loose.IsOk());
    CHECK(Loose->DifferentPixels == 2);
    CHECK(Loose->DifferentPercent == doctest::Approx(2.0f));
    CHECK(Loose->LargestDifference == 100);
    CHECK(Loose->bMatches);

    // The same two pixels fail a test that allows 1%, and the difference marks them in red
    const TResult<FImageComparison> Strict = FGoldenImages::Compare(Actual, Reference, 6, 1.0f);
    REQUIRE(Strict.IsOk());
    CHECK_FALSE(Strict->bMatches);
    CHECK(Strict->Difference.Pixels[0] > 128);
    CHECK(Strict->Difference.Pixels[1] == 0);
    CHECK(Strict->Difference.Pixels[4] == Strict->Difference.Pixels[5]);

    // A tolerance below the small drift of every pixel fails them all
    const TResult<FImageComparison> Exact = FGoldenImages::Compare(Actual, Reference, 2, 1.0f);
    REQUIRE(Exact.IsOk());
    CHECK(Exact->DifferentPixels == 100);
}

TEST_CASE("FGoldenImages::Compare fails for pictures of different sizes")
{
    const FImage Square = FGoldenImageTestLibrary::MakeImage(4, 4, 0, 0, 0);
    CHECK(FGoldenImages::Compare(Square, FGoldenImageTestLibrary::MakeImage(4, 5, 0, 0, 0), 0, 0.0f).IsError());
}

TEST_CASE("FGoldenImages::Compare fails for pictures stored as blocks")
{
    FImage Blocks = FGoldenImageTestLibrary::MakeImage(4, 4, 0, 0, 0);
    Blocks.Format = EImageFormat::Bc7;
    CHECK(FGoldenImages::Compare(Blocks, FGoldenImageTestLibrary::MakeImage(4, 4, 0, 0, 0), 0, 0.0f).IsError());
}

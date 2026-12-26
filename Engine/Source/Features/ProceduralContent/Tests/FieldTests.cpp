#include "ProceduralContent/Fields/Libraries/LFieldImagesLibrary.h"
#include "ProceduralContent/Fields/Types/TGrid2D.h"
#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"

#include <doctest/doctest.h>

TEST_CASE("A grid holds a value at each sample, finds samples by place and blends between them")
{
    TGrid2D<float> Grid(3, 2, 100.0f, FVector2(1000.0f, 2000.0f), 0.0f);
    CHECK(Grid.GetWidth() == 3);
    CHECK(Grid.GetHeight() == 2);
    CHECK(Grid.GetEnd() == FVector2(1200.0f, 2100.0f));
    Grid.Set(1, 0, 10.0f);
    Grid.Set(2, 0, 20.0f);
    Grid.Edit(1, 1) = 30.0f;
    CHECK(Grid.Get(1, 0) == 10.0f);
    CHECK(Grid.IsInside(2, 1));
    CHECK_FALSE(Grid.IsInside(3, 0));
    CHECK(Grid.GetLocation(2, 1) == FVector2(1200.0f, 2100.0f));
    CHECK(Grid.ToGrid(FVector2(1150.0f, 2000.0f)) == FVector2(1.5f, 0.0f));

    CHECK(Grid.Sample(FVector2(1150.0f, 2000.0f)) == doctest::Approx(15.0f));
    CHECK(Grid.Sample(FVector2(1100.0f, 2050.0f)) == doctest::Approx(20.0f));
    CHECK(Grid.SampleNearest(FVector2(1140.0f, 2010.0f)) == 10.0f);

    // Beyond the edge it holds the edge's values
    CHECK(Grid.Sample(FVector2(5000.0f, 2000.0f)) == doctest::Approx(20.0f));
    CHECK(Grid.GetClamped(-4, 9) == Grid.Get(0, 1));
}

TEST_CASE("A grid fills the same on worker threads as on one thread")
{
    FNoiseSettings Settings;
    Settings.Scale = 3000.0f;
    TGrid2D<float> One(64, 48, 250.0f);
    TGrid2D<float> Many(64, 48, 250.0f);
    const auto Draw = [&Settings](int32, int32, FVector2 Location) { return LNoiseLibrary::Sample(Settings, 21, Location); };
    One.Fill(Draw);
    MJobSystem Jobs(3);
    Many.Fill(Jobs, Draw);
    bool bSame = true;
    for (int32 Y = 0; Y < One.GetHeight(); ++Y)
    {
        for (int32 X = 0; X < One.GetWidth(); ++X)
        {
            bSame = bSame && One.Get(X, Y) == Many.Get(X, Y);
        }
    }
    CHECK(bSame);
}

TEST_CASE("Pictures of fields show values in grays and indices in their colors")
{
    TGrid2D<float> Values(2, 1, 100.0f);
    Values.Set(0, 0, -1.0f);
    Values.Set(1, 0, 1.0f);
    const FImage Grays = LFieldImagesLibrary::FromValues(Values, -1.0f, 1.0f);
    REQUIRE(Grays.Pixels.Num() == 8);
    CHECK(Grays.Pixels[0] == 0);
    CHECK(Grays.Pixels[4] == 255);
    CHECK(Grays.Pixels[7] == 255);

    TGrid2D<int32> Indices(2, 1, 100.0f);
    Indices.Set(0, 0, 1);
    Indices.Set(1, 0, 7);
    const FColor Colors[] = {FColor::Red(), FColor::Green()};
    const FImage Map = LFieldImagesLibrary::FromIndices(Indices, Colors);
    CHECK(Map.Pixels[1] == 255);
    CHECK(Map.Pixels[4] == 255);
    CHECK(Map.Pixels[6] == 255);

    const FImage Noise = LFieldImagesLibrary::FromNoise(FNoiseSettings(), 3, FVector2::Zero(), 50000.0f, 32);
    CHECK(Noise.Width == 32);
    CHECK(Noise.Height == 32);
    CHECK(Noise.Pixels.Num() == 32 * 32 * 4);
}

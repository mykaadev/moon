#include "ProceduralContent/Fields/Types/TGrid2D.h"
#include "ProceduralContent/Noise/Libraries/LNoiseLibrary.h"

#include <doctest/doctest.h>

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

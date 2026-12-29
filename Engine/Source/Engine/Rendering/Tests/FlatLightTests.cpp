#include "Rendering/Libraries/LFlatLightsLibrary.h"

#include "Rendering/Types/FRenderFrame.h"
#include "World/Solids/Interfaces/ISolids.h"

#include <doctest/doctest.h>

// A frame of a 2D scene seen from the front, with one bare lamp of 100 candela at At
static FRenderFrame MakeLitFrame(FVector2 At)
{
    FRenderFrame Frame;
    Frame.Plane.Plane = EScenePlane::Side;
    Frame.Plane.bFlat = true;
    FRenderLight& Light = Frame.Lights.Emplace();
    Light.Position = Frame.Plane.FromPlane(At);
    Light.Intensity = FLinearColor(100.0f, 100.0f, 100.0f);
    Light.Range = 1000.0f;
    return Frame;
}

// A solid box from Min to Max of a 2D scene seen from the front
static FSolidBody MakeBox(FVector2 Min, FVector2 Max)
{
    FSolidBody Body;
    Body.Now.Location = FVector(0.0f, (Min.X + Max.X) * 0.5f, (Min.Y + Max.Y) * 0.5f);
    Body.Before = Body.Now;
    Body.HalfSize = FVector(1000.0f, (Max.X - Min.X) * 0.5f, (Max.Y - Min.Y) * 0.5f);
    return Body;
}

TEST_CASE("FlatLights.Shadows")
{
    // A box to the right of the lamp is lit itself, up to its far side, and dark behind; all else stays open. One around the lamp hides nothing
    static constexpr float Far = 500.0f;
    FFlatLights Lights = LFlatLightsLibrary::Make(MakeLitFrame(FVector2(300.0f, 40.0f)), FVector2(-Far, -Far), FVector2(Far, Far));
    REQUIRE(Lights.Each.Num() == 1);
    const FSolidBody Bodies[] = {
        MakeBox(FVector2(400.0f, -60.0f), FVector2(500.0f, 140.0f)), MakeBox(FVector2(290.0f, 30.0f), FVector2(310.0f, 50.0f))};
    LFlatLightsLibrary::AddShadows(Bodies, 1.0f, Lights);
    const auto GetDistance = [&Lights](float Turn) { return 1.0f / Lights.Closeness[static_cast<int32>(Turn * FFlatLights::Ways) & (FFlatLights::Ways - 1)]; };
    CHECK(GetDistance(0.0f) == doctest::Approx(200.0f));
    CHECK(GetDistance(1.0f / 16.0f) > 200.0f);
    CHECK(GetDistance(0.25f) > 10000.0f);
    CHECK(GetDistance(0.5f) > 10000.0f);
    CHECK(GetDistance(0.75f) > 10000.0f);

    // The box starts at its near side
    CHECK(Lights.Closeness[FFlatLights::Ways] == doctest::Approx(0.01f));
    CHECK(Lights.Closeness[FFlatLights::Ways + FFlatLights::Ways / 2] == 0.0f);

    // Below the middle as above it, across the way where the numbers start again
    CHECK(GetDistance(0.98f) == doctest::Approx(GetDistance(0.02f)).epsilon(0.01));
}

TEST_CASE("FlatLights.Brightness")
{
    // A lamp out of reach of the view is left out; one in it gives its candela over the distance in meters squared, and nothing past its range
    const FRenderFrame Frame = MakeLitFrame(FVector2());
    CHECK(LFlatLightsLibrary::Make(Frame, FVector2(1100.0f, 0.0f), FVector2(2000.0f, 10.0f)).Each.IsEmpty());
    const FFlatLights Lights = LFlatLightsLibrary::Make(Frame, FVector2(-1.0f, -1.0f), FVector2(1.0f, 1.0f));
    CHECK(LFlatLightsLibrary::GetLight(Lights, FVector2(200.0f, 0.0f)).G == doctest::Approx(25.0f).epsilon(0.1));
    CHECK(LFlatLightsLibrary::GetLight(Lights, FVector2(0.0f, 1001.0f)).G == 0.0f);

    // An eye that is used to an even light sees sprites as their textures are
    FFlatLights Even;
    Even.Even = FLinearColor(300.0f, 300.0f, 300.0f);
    CHECK(LFlatLightsLibrary::GetScale(LFlatLightsLibrary::Measure(Even, FVector2(), FVector2(1.0f, 1.0f))) == doctest::Approx(1.0f / 300.0f));
}

TEST_CASE("FlatFog.Thickness")
{
    // From the side: clear on the plane and before it, a fiftieth left at the end of the visibility, and nothing at all in other scenes
    FRenderFrame Frame = MakeLitFrame(FVector2());
    CHECK(!FFlatFog::Find(Frame.Scene, Frame.Plane).IsSet());
    FRenderFog& Seen = Frame.Scene.Fog.Emplace();
    Seen.Visibility = 1000.0f;
    Seen.Height = 200.0f;
    Seen.Above = -50.0f;
    const FFlatFog Side = FFlatFog::Find(Frame.Scene, Frame.Plane).GetValue();
    CHECK(Side.Base == doctest::Approx(50.0f));
    CHECK(Side.GetThickness(-300.0f) == 0.0f);
    CHECK(Side.GetThickness(0.0f) == 0.0f);
    CHECK(LMathLibrary::Exp(-Side.GetThickness(1000.0f)) == doctest::Approx(0.02f).epsilon(0.1));
    CHECK(Side.GetThickness(1.0e9f) < 10.0f);

    // From above: the lower the thicker, and what is high enough stands out of it
    Frame.Plane.Plane = EScenePlane::TopDown;
    const FFlatFog Above = FFlatFog::Find(Frame.Scene, Frame.Plane).GetValue();
    CHECK(Above.GetThickness(50.0f) == doctest::Approx(3.912f * 0.2f).epsilon(0.02));
    CHECK(Above.GetThickness(-150.0f) == doctest::Approx(3.912f * 0.4f).epsilon(0.02));
    CHECK(Above.GetThickness(3000.0f) == 0.0f);
    Frame.Plane.bFlat = false;
    CHECK(!FFlatFog::Find(Frame.Scene, Frame.Plane).IsSet());
}

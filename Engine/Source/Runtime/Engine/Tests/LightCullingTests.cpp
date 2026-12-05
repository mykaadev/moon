#include "Math/FMatrix44.h"
#include "Math/FQuat.h"
#include "Rendering/Library/FLightCulling.h"

#include <doctest/doctest.h>

// Views and lights the light culling tests share
class FLightCullingTestLibrary final
{
public: // Functions
    FLightCullingTestLibrary() = delete;

    /** The planes of a square view with a 90 degree field of view, looking along +X from the eye */
    static void GetPlanes(float (&OutPlanes)[6][4])
    {
        const FMatrix44 ViewProjection = FMatrix44::Perspective(FMath::DegreesToRadians(90.0f), 1.0f, 10.0f) * FMatrix44::View(FVector::Zero(), FQuat::Identity());
        ViewProjection.GetViewPlanes(OutPlanes);
    }

    /** A point light at Position, relative to the eye, reaching Range */
    [[nodiscard]] static FDrawLight MakePoint(const FVector& Position, float Range)
    {
        return {.Position = {Position.X, Position.Y, Position.Z}, .Range = Range, .Intensity = {1.0f, 1.0f, 1.0f}};
    }
};

TEST_CASE("Of forty lights in view, the 32 nearest the eye are kept, the same ones every time, and the rest are counted as dropped")
{
    float Planes[6][4];
    FLightCullingTestLibrary::GetPlanes(Planes);
    TArray<FDrawLight> Lights;
    for (int32 Index = 39; Index >= 0; --Index)
    {
        Lights.Add(FLightCullingTestLibrary::MakePoint({100.0f * static_cast<float>(Index + 1), 0.0f, 0.0f}, 50.0f));
    }
    int32 Dropped = 0;
    FLightCulling::Select(Lights, Planes, Dropped);
    REQUIRE(Lights.Num() == FLightCulling::MaxLights);
    CHECK(Dropped == 8);
    for (int32 Rank = 0; Rank < Lights.Num(); ++Rank)
    {
        CHECK(Lights[Rank].Position[0] == doctest::Approx(100.0f * static_cast<float>(Rank + 1)));
    }

    // Of two lights as near, the one added first is kept
    TArray<FDrawLight> Tied;
    for (int32 Index = 0; Index < 33; ++Index)
    {
        FDrawLight Light = FLightCullingTestLibrary::MakePoint({500.0f, 0.0f, 0.0f}, 50.0f);
        Light.Intensity[0] = static_cast<float>(Index);
        Tied.Add(Light);
    }
    FLightCulling::Select(Tied, Planes, Dropped);
    REQUIRE(Tied.Num() == FLightCulling::MaxLights);
    CHECK(Dropped == 1);
    CHECK(Tied[0].Intensity[0] == doctest::Approx(0.0f));
    CHECK(Tied.Last().Intensity[0] == doctest::Approx(31.0f));
}

TEST_CASE("A light is kept when its reach meets the view: a spot's cone counts, not its whole ball")
{
    float Planes[6][4];
    FLightCullingTestLibrary::GetPlanes(Planes);
    const FDrawLight Behind = FLightCullingTestLibrary::MakePoint({-1000.0f, 0.0f, 0.0f}, 500.0f);
    const FDrawLight Around = FLightCullingTestLibrary::MakePoint({-100.0f, 0.0f, 0.0f}, 1000.0f);
    FDrawLight Away = Around;
    Away.Direction[0] = -1.0f;
    Away.CosInner = FMath::Cos(FMath::DegreesToRadians(20.0f));
    Away.CosOuter = FMath::Cos(FMath::DegreesToRadians(30.0f));
    FDrawLight Toward = Away;
    Toward.Direction[0] = 1.0f;
    TArray<FDrawLight> Lights{Behind, Around, Away, Toward};
    int32 Dropped = 0;
    FLightCulling::Select(Lights, Planes, Dropped);
    CHECK(Dropped == 0);
    REQUIRE(Lights.Num() == 2);
    CHECK(Lights[0].Direction[0] == doctest::Approx(1.0f));
    CHECK(Lights[0].CosOuter == doctest::Approx(-2.0f));
    CHECK(Lights[1].CosOuter == doctest::Approx(Toward.CosOuter));
}

TEST_CASE("A spot's ball holds its tip and the rim of its cap, narrow or wide, and is smaller than the point light's")
{
    for (const float Angle : {10.0f, 30.0f, 44.0f, 46.0f, 60.0f, 89.0f})
    {
        FDrawLight Spot = FLightCullingTestLibrary::MakePoint(FVector::Zero(), 1000.0f);
        Spot.CosOuter = FMath::Cos(FMath::DegreesToRadians(Angle));
        float Sphere[4];
        FLightCulling::GetBounds(Spot, Sphere);
        const FVector Center{Sphere[0], Sphere[1], Sphere[2]};
        const float Sine = FMath::Sin(FMath::DegreesToRadians(Angle));
        CAPTURE(Angle);
        CHECK(Center.Length() <= Sphere[3] + 0.01f);
        CHECK((FVector{1000.0f * Spot.CosOuter, 1000.0f * Sine, 0.0f} - Center).Length() <= Sphere[3] + 0.01f);
        CHECK((FVector{1000.0f, 0.0f, 0.0f} - Center).Length() <= Sphere[3] + 0.01f);
        CHECK(Sphere[3] < 1000.0f);
    }
}

TEST_CASE("A light without a range ends where it falls to 1 lux, by its brightest color; a set range is kept")
{
    FRenderLight Light;
    Light.Intensity = FLinearColor(25.0f, 100.0f, 4.0f, 1.0f);
    CHECK(FLightCulling::GetRange(Light) == doctest::Approx(1000.0f));
    Light.Range = 250.0f;
    CHECK(FLightCulling::GetRange(Light) == doctest::Approx(250.0f));
}

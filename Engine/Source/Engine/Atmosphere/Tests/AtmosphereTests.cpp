#include "Atmosphere/Components/AtmosphereComponents.h"
#include "Atmosphere/MAtmosphere.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Math/FRotator.h"
#include "Rendering/Library/FRenderFrames.h"
#include "World/MWorld.h"

#include <doctest/doctest.h>

// A world of the editor whose registered types hold the sky, and what its views see
class MAtmosphereTest final
{
public: // Functions
    /** Constructor */
    MAtmosphereTest()
    {
        MAtmosphere::RegisterComponents(Types);
        MAtmosphere::RegisterSubsystem(Types);
        World = MWorld::Create(&Types, EWorldType::Edit);
    }

    /** An entity with a sun of Lux that stands Elevation degrees above the horizon, and a sky when bSky */
    MEntity MakeSun(float Elevation, float Lux, bool bSky) const
    {
        const MEntity Sun = World->CreateEntity("Sun");
        Sun.AddComponent<FTransformComponent>().Local.Rotation = FRotator{.Pitch = -Elevation}.ToQuat();
        Sun.AddComponent<FDirectionalLightComponent>().Illuminance = Lux;
        if (bSky)
        {
            Sun.AddComponent<FSkyComponent>();
        }
        return Sun;
    }

    /** What a view sees with its eye Height centimeters up, after a frame of the editor */
    [[nodiscard]] FSceneView See(float Height = 200.0f)
    {
        World->EditUpdate(1.0f / 60.0f);
        FSceneView View;
        View.Eye = {0.0f, 0.0f, Height};
        bFoundAny = FRenderFrames::AddLights(*World, View).bAny;
        return View;
    }

public: // Variables
    /** The types of the world */
    MComponentRegistry Types;

    /** The world */
    TUniquePtr<MWorld> World;

    /** True when the last view found a light */
    bool bFoundAny = false;
};

TEST_CASE("A sky shows with the sun of its own entity, whatever brighter sun and sky light the scene has")
{
    MAtmosphereTest Test;
    Test.MakeSun(10.0f, 200000.0f, false);
    const MEntity Sky = Test.MakeSun(45.0f, 100000.0f, true);
    Sky.EditComponent<FTransformComponent>().Local.Location = {0.0f, 0.0f, 100.0f};
    Test.World->CreateEntity("Sky Light").AddComponent<FSkyLightComponent>();
    const FSceneView View = Test.See(100100.0f);
    REQUIRE(View.Sky.IsSet());
    CHECK(Test.bFoundAny);
    CHECK(View.SunDirection.Z == doctest::Approx(-FMath::Sin(FMath::DegreesToRadians(45.0f))));
    CHECK(View.SunLight.R == doctest::Approx(100000.0f));
    CHECK(View.SkyLight.R == 0.0f);
    CHECK(View.Sky.GetValue().Height == doctest::Approx(1.0f));
}

TEST_CASE("A sky without a sun, or switched off, leaves the view as it was")
{
    MAtmosphereTest Test;
    const MEntity Sky = Test.World->CreateEntity("Sky");
    Sky.AddComponent<FTransformComponent>();
    Sky.AddComponent<FSkyComponent>();
    CHECK_FALSE(Test.See().Sky.IsSet());
    CHECK_FALSE(Test.bFoundAny);
    Sky.AddComponent<FDirectionalLightComponent>();
    CHECK(Test.See().Sky.IsSet());
    Sky.SetActive(false);
    CHECK_FALSE(Test.See().Sky.IsSet());
}

TEST_CASE("The sky with the brightest sun shows")
{
    MAtmosphereTest Test;
    Test.MakeSun(20.0f, 50000.0f, true);
    Test.MakeSun(70.0f, 80000.0f, true);
    Test.MakeSun(30.0f, 60000.0f, true);
    CHECK(Test.See().SunLight.G == doctest::Approx(80000.0f));
}

TEST_CASE("A sun below the planet's edge casts no shadows, and from high up the edge lies lower")
{
    MAtmosphereTest Test;
    const MEntity Sky = Test.MakeSun(0.0f, 100000.0f, true);
    const auto Casts = [&Test, &Sky](float Elevation, float Height)
    {
        Sky.EditComponent<FTransformComponent>().Local.Rotation = FRotator{.Pitch = -Elevation}.ToQuat();
        return Test.See(Height).bSunShadows;
    };
    CHECK(Casts(5.0f, 200.0f));
    CHECK(Casts(-0.1f, 200.0f));
    CHECK_FALSE(Casts(-1.0f, 200.0f));

    // 30 km up the edge is 5.6 degrees below the horizon
    CHECK(Casts(-5.0f, 3000000.0f));
    CHECK_FALSE(Casts(-7.0f, 3000000.0f));
}

#include "Atmosphere/Components/CCloudsComponent.h"
#include "Atmosphere/Components/CFogComponent.h"
#include "Atmosphere/Components/CMoonComponent.h"
#include "Atmosphere/Components/CSkyComponent.h"
#include "Atmosphere/Components/CStarsComponent.h"
#include "Atmosphere/Components/CWindComponent.h"
#include "Atmosphere/Libraries/LWindsLibrary.h"
#include "Atmosphere/Subsystems/SAtmosphereSubsystem.h"
#include "Core/Math/Types/FRotator.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "World/Components/CDirectionalLightComponent.h"
#include "World/Components/CSkyLightComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"

#include <doctest/doctest.h>

// Written by the build: registers the components that Atmosphere's headers define
void RegisterTypesOfAtmosphere(MComponentRegistry& Types);

// A world of the editor whose registered types hold the sky, and what its views see
class MAtmosphereTest final
{
public: // Functions
    /** Constructor */
    MAtmosphereTest()
    {
        RegisterTypesOfAtmosphere(Types);
        SAtmosphereSubsystem::RegisterSubsystem(Types);
        World = MWorld::Create(&Types, EWorldType::Edit);
    }

    /** An entity with a sun of Lux at Elevation degrees above the horizon */
    FEntity MakeSun(float Elevation, float Lux, bool bSky) const
    {
        const FEntity Sun = World->CreateEntity("Sun");
        Sun.AddComponent<CTransformComponent>().Local.Rotation = FRotator(-Elevation, 0.0f, 0.0f).ToQuat();
        Sun.AddComponent<CDirectionalLightComponent>().Illuminance = Lux;
        if (bSky)
        {
            Sun.AddComponent<CSkyComponent>();
        }
        return Sun;
    }

    /** An entity with a moon that stands Elevation degrees above the horizon, its light turned by Yaw */
    FEntity MakeMoon(float Elevation, float Yaw) const
    {
        const FEntity Moon = World->CreateEntity("Moon");
        Moon.AddComponent<CTransformComponent>().Local.Rotation = FRotator(-Elevation, Yaw, 0.0f).ToQuat();
        Moon.AddComponent<CMoonComponent>();
        return Moon;
    }

    /** What a view sees with its eye Height centimeters up, after a frame of the editor */
    [[nodiscard]] FSceneView See(float Height = 200.0f)
    {
        World->EditUpdate(1.0f / 60.0f);
        FSceneView View;
        View.Eye = FVector(0.0f, 0.0f, Height);
        bFoundAny = LRenderFramesLibrary::AddLights(*World, View).bAny;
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
    const FEntity Sky = Test.MakeSun(45.0f, 100000.0f, true);
    Sky.EditComponent<CTransformComponent>().Local.Location = FVector(0.0f, 0.0f, 100.0f);
    Test.World->CreateEntity("Sky Light").AddComponent<CSkyLightComponent>();
    const FSceneView View = Test.See(100100.0f);
    REQUIRE(View.Sky.IsSet());
    CHECK(Test.bFoundAny);
    CHECK(View.SunDirection.Z == doctest::Approx(-LMathLibrary::Sin(LMathLibrary::DegreesToRadians(45.0f))));
    CHECK(View.SunLight.R == doctest::Approx(100000.0f));
    CHECK(View.SkyLight.R == 0.0f);
    CHECK(View.Sky.GetValue().Height == doctest::Approx(1.0f));
}

TEST_CASE("A sky without a sun, or switched off, leaves the view as it was")
{
    MAtmosphereTest Test;
    const FEntity Sky = Test.World->CreateEntity("Sky");
    Sky.AddComponent<CTransformComponent>();
    Sky.AddComponent<CSkyComponent>();
    CHECK_FALSE(Test.See().Sky.IsSet());
    CHECK_FALSE(Test.bFoundAny);
    Sky.AddComponent<CDirectionalLightComponent>();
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
    const FEntity Sky = Test.MakeSun(0.0f, 100000.0f, true);
    const auto Casts = [&Test, &Sky](float Elevation, float Height)
    {
        Sky.EditComponent<CTransformComponent>().Local.Rotation = FRotator(-Elevation, 0.0f, 0.0f).ToQuat();
        return Test.See(Height).bSunShadows;
    };
    CHECK(Casts(5.0f, 200.0f));
    CHECK(Casts(-0.1f, 200.0f));
    CHECK_FALSE(Casts(-1.0f, 200.0f));

    // 30 km up the edge is 5.6 degrees below the horizon
    CHECK(Casts(-5.0f, 3000000.0f));
    CHECK_FALSE(Casts(-7.0f, 3000000.0f));
}

TEST_CASE("Stars and a moon show in a sky, turned as their entities are, and not without one")
{
    MAtmosphereTest Test;
    const FQuat Turned = FRotator(30.0f, 50.0f, 0.0f).ToQuat();
    const FEntity Stars = Test.World->CreateEntity("Stars");
    Stars.AddComponent<CTransformComponent>().Local.Rotation = Turned;
    Stars.AddComponent<CStarsComponent>().MilkyWay = 0.5f;
    const FEntity Moon = Test.MakeMoon(40.0f, 0.0f);
    CHECK_FALSE(Test.See().Sky.IsSet());

    Test.MakeSun(45.0f, 100000.0f, true);
    const FRenderSky Sky = Test.See().Sky.GetValue();
    REQUIRE(Sky.Stars.IsSet());
    REQUIRE(Sky.Moon.IsSet());
    CHECK(Sky.Stars.GetValue().MilkyWay == doctest::Approx(0.5f));
    CHECK(Sky.Stars.GetValue().Rotation.RotateVector(FVector::Up()).X == doctest::Approx(Turned.RotateVector(FVector::Up()).X));
    CHECK(Sky.Moon.GetValue().Size == doctest::Approx(2.0f));
    Moon.SetActive(false);
    CHECK_FALSE(Test.See().Sky.GetValue().Moon.IsSet());
}

TEST_CASE("The moon lights the view while the sun is down, less the less of it is lit")
{
    MAtmosphereTest Test;
    const FEntity Sun = Test.MakeSun(10.0f, 100000.0f, true);
    const FEntity Moon = Test.MakeMoon(30.0f, 180.0f);
    CHECK(Test.See().SunLight.R == doctest::Approx(100000.0f));
    CHECK_FALSE(Test.See().Sky.GetValue().bMoonlight);

    // Opposite the sun it is full
    Sun.EditComponent<CTransformComponent>().Local.Rotation = FRotator(30.0f, 0.0f, 0.0f).ToQuat();
    const FSceneView Full = Test.See();
    CHECK(Full.Sky.GetValue().bMoonlight);
    CHECK(Full.Sky.GetValue().SunLight.R == doctest::Approx(100000.0f));
    CHECK(Full.SunDirection.Z == doctest::Approx(-0.5f));
    CHECK(Full.SunLight.B == doctest::Approx(0.3f));
    CHECK(Full.bSunShadows);

    // A half one gives about a tenth
    Moon.EditComponent<CTransformComponent>().Local.Rotation = FRotator(-60.0f, 0.0f, 0.0f).ToQuat();
    CHECK(Test.See().SunLight.B == doctest::Approx(0.3f * LMathLibrary::Pow(0.5f, 3.3f)).epsilon(0.001));

    // With both down there are no shadows
    Moon.EditComponent<CTransformComponent>().Local.Rotation = FRotator(20.0f, 0.0f, 0.0f).ToQuat();
    CHECK_FALSE(Test.See().Sky.GetValue().bMoonlight);
    CHECK_FALSE(Test.See().bSunShadows);
}

TEST_CASE("Clouds show in a sky, counted from its ground, and not without one or while switched off")
{
    MAtmosphereTest Test;
    const FEntity Clouds = Test.World->CreateEntity("Clouds");
    Clouds.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 0.0f, 100000.0f);
    Clouds.AddComponent<CCloudsComponent>().Coverage = 0.7f;
    CHECK_FALSE(Test.See().Sky.IsSet());

    // The sky's ground is 500 m below the clouds' entity, and the clouds 1500 m above that
    const FEntity Sky = Test.MakeSun(45.0f, 100000.0f, true);
    Sky.EditComponent<CTransformComponent>().Local.Location = FVector(0.0f, 0.0f, 50000.0f);
    const FRenderSky Seen = Test.See(350000.0f).Sky.GetValue();
    REQUIRE(Seen.Clouds.IsSet());
    CHECK(Seen.Clouds.GetValue().Coverage == doctest::Approx(0.7f));
    CHECK(Seen.Clouds.GetValue().Bottom == doctest::Approx(2.0f));
    CHECK(Seen.Clouds.GetValue().Thickness == doctest::Approx(1.5f));
    CHECK(Seen.Clouds.GetValue().Place.X == 0.0f);
    Clouds.SetActive(false);
    CHECK_FALSE(Test.See().Sky.GetValue().Clouds.IsSet());
}

TEST_CASE("The wind moves the clouds along their forward arrow in a game, and a new wind moves them on from there")
{
    MComponentRegistry Types;
    RegisterTypesOfAtmosphere(Types);
    SAtmosphereSubsystem::RegisterSubsystem(Types);
    const TUniquePtr<MWorld> World = MWorld::Create(&Types, EWorldType::Game);
    const FEntity Sky = World->CreateEntity("Sky");
    Sky.AddComponent<CTransformComponent>();
    Sky.AddComponent<CDirectionalLightComponent>();
    Sky.AddComponent<CSkyComponent>();
    const FEntity Clouds = World->CreateEntity("Clouds");
    Clouds.AddComponent<CTransformComponent>().Local.Rotation = FRotator(0.0f, 90.0f, 0.0f).ToQuat();
    Clouds.AddComponent<CCloudsComponent>().Wind = 2000.0f;
    const auto GetDrift = [&World]
    {
        FSceneView View;
        LRenderFramesLibrary::AddLights(*World, View);
        return View.Sky.GetValue().Clouds.GetValue().Place.Y * -100000.0f;
    };
    World->Update(0.1f);
    const float First = GetDrift();
    CHECK(First == doctest::Approx(200.0f));
    Clouds.EditComponent<CCloudsComponent>().Wind = -1000.0f;
    World->Update(0.1f);
    CHECK(GetDrift() == doctest::Approx(First - 100.0f));
}

TEST_CASE("A wind blows along its forward arrow, moves its gusts while the game runs, and games can ask for it")
{
    MComponentRegistry Types;
    RegisterTypesOfAtmosphere(Types);
    SAtmosphereSubsystem::RegisterSubsystem(Types);
    const TUniquePtr<MWorld> World = MWorld::Create(&Types, EWorldType::Game);
    const auto See = [&World]
    {
        FSceneView View;
        LRenderFramesLibrary::AddLights(*World, View);
        return View.Wind;
    };
    World->Update(0.1f);
    CHECK_FALSE(See().IsSet());
    CHECK(LWindsLibrary::GetVelocity(*World, FVector::Zero()) == FVector::Zero());

    const FEntity Wind = World->CreateEntity("Wind");
    Wind.AddComponent<CTransformComponent>().Local.Rotation = FRotator(0.0f, 90.0f, 0.0f).ToQuat();
    Wind.AddComponent<CWindComponent>().Speed = 1000.0f;
    World->Update(0.1f);
    const FRenderWind Seen = See().GetValue();
    CHECK(Seen.Direction.Y == doctest::Approx(1.0f));
    CHECK(Seen.Speed == doctest::Approx(1000.0f));
    CHECK(Seen.Drift.Y == doctest::Approx(100.0f));
    CHECK(Seen.Time == doctest::Approx(0.1f));
    const FVector Air = LWindsLibrary::GetVelocity(*World, FVector(0.0f, 0.0f, 100.0f));
    CHECK(Air.Y >= 500.0f);
    CHECK(Air.Y <= 1500.0f);
    CHECK(LMathLibrary::Abs(Air.X) < 0.01f);

    // One that points up does not blow, nor does one that is switched off
    Wind.EditComponent<CTransformComponent>().Local.Rotation = FRotator(90.0f, 0.0f, 0.0f).ToQuat();
    World->Update(0.1f);
    CHECK_FALSE(See().IsSet());
    Wind.EditComponent<CTransformComponent>().Local.Rotation = FQuat();
    World->Update(0.1f);
    CHECK(See().IsSet());
    Wind.SetActive(false);
    CHECK_FALSE(See().IsSet());
}

TEST_CASE("A wind stands still in the editor, and shows its lean there")
{
    MAtmosphereTest Test;
    const FEntity Wind = Test.World->CreateEntity("Wind");
    Wind.AddComponent<CTransformComponent>();
    Wind.AddComponent<CWindComponent>();
    REQUIRE(Test.See().Wind.IsSet());
    CHECK(Test.See().Wind.GetValue().Time == 0.0f);
}

TEST_CASE("A fog shows with and without a sky, counted from its entity's height, and not while it is switched off")
{
    MAtmosphereTest Test;
    const FEntity Fog = Test.World->CreateEntity("Fog");
    Fog.AddComponent<CTransformComponent>().Local.Location = FVector(0.0f, 0.0f, 150.0f);
    Fog.AddComponent<CFogComponent>().Visibility = 20000.0f;
    const FSceneView View = Test.See(200.0f);
    REQUIRE(View.Fog.IsSet());
    CHECK(View.Fog.GetValue().Above == doctest::Approx(50.0f));
    CHECK(View.Fog.GetValue().Visibility == doctest::Approx(20000.0f));
    CHECK_FALSE(View.Sky.IsSet());
    CHECK(View.Fog.GetValue().Height == doctest::Approx(1000.0f));
    CHECK(View.Fog.GetValue().bLightShafts);
    Fog.EditComponent<CFogComponent>().bLightShafts = false;
    CHECK_FALSE(Test.See().Fog.GetValue().bLightShafts);
    const FEntity Sky = Test.MakeSun(45.0f, 100000.0f, true);
    CHECK(Test.See().Sky.GetValue().bFadeDistance);
    Sky.EditComponent<CSkyComponent>().bFadeDistance = false;
    CHECK_FALSE(Test.See().Sky.GetValue().bFadeDistance);
    CHECK(Test.See().Sky.IsSet());
    CHECK(Test.See().Fog.IsSet());
    Fog.SetActive(false);
    CHECK_FALSE(Test.See().Fog.IsSet());
}

TEST_CASE("The thickest of several fogs shows")
{
    MAtmosphereTest Test;
    for (const float Visibility : {50000.0f, 10000.0f, 30000.0f})
    {
        const FEntity Fog = Test.World->CreateEntity("Fog");
        Fog.AddComponent<CTransformComponent>();
        Fog.AddComponent<CFogComponent>().Visibility = Visibility;
    }
    CHECK(Test.See().Fog.GetValue().Visibility == doctest::Approx(10000.0f));
}

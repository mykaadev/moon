#include "Atmosphere/Components/CMoonComponent.h"
#include "Atmosphere/Components/CPlantPusherComponent.h"
#include "Atmosphere/Components/CSkyComponent.h"
#include "Atmosphere/Components/CWindComponent.h"
#include "Atmosphere/Components/CWindSourceComponent.h"
#include "Atmosphere/Libraries/LWindsLibrary.h"
#include "Atmosphere/Types/FPlantSettings.h"
#include "Atmosphere/Subsystems/SAtmosphereSubsystem.h"
#include "Core/Math/Types/FRotator.h"
#include "Rendering/Libraries/LRenderFramesLibrary.h"
#include "World/Components/CDirectionalLightComponent.h"
#include "World/Components/CSkyLightComponent.h"
#include "World/Components/CSceneSettingsComponent.h"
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

    // A blast moves the air away from it, for code and for the picture
    const FEntity Blast = World->CreateEntity("Blast");
    Blast.AddComponent<CTransformComponent>();
    CWindSourceComponent& Source = Blast.AddComponent<CWindSourceComponent>();
    Source.Flow = EWindFlow::Outward;
    Source.Radius = 500.0f;
    World->Update(0.1f);
    CHECK(See().GetValue().Sources.Num() == 1);
    CHECK(LWindsLibrary::GetVelocity(*World, FVector(0.0f, -100.0f, 0.0f)).Y < -100.0f);
    CHECK(LWindsLibrary::GetVelocity(*World, FVector(0.0f, 600.0f, 0.0f)) == FVector::Zero());
    Blast.SetActive(false);

    // What pushes plants is seen near the eye, and the plants have time to stand up again
    const FEntity Pusher = World->CreateEntity("Pusher");
    Pusher.AddComponent<CTransformComponent>();
    Pusher.AddComponent<CPlantPusherComponent>();
    World->Update(0.1f);
    CHECK(See().GetValue().Pushers.Num() == 1);
    Pusher.EditComponent<CTransformComponent>().Local.Location = FVector(100000.0f, 0.0f, 0.0f);
    World->Update(0.1f);
    CHECK(See().GetValue().Pushers.IsEmpty());

    // As far as the scene says
    Pusher.EditComponent<CTransformComponent>().Local.Location = FVector(3000.0f, 0.0f, 0.0f);
    World->Update(0.1f);
    CHECK(See().GetValue().Pushers.IsEmpty());
    const FEntity Settings = World->CreateEntity("Settings");
    Settings.AddComponent<CSceneSettingsComponent>();
    Settings.AddComponent<FPlantSettings>().GiveWayWithin = 4000.0f;
    CHECK(See().GetValue().Pushers.Num() == 1);
    Pusher.SetActive(false);
    World->Update(0.1f);
    CHECK(See().IsSet());
    World->Update(FRenderWind::PushLasts);
    CHECK_FALSE(See().IsSet());
}

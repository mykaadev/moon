#include "Atmosphere/MAtmosphere.h"

#include "Atmosphere/Components/AtmosphereComponents.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Rendering/RenderingTypes.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogAtmosphere{"Atmosphere"};

static constexpr float CentimetersPerKilometer = 100000.0f;

// Half the width of the sun in the sky, in degrees
static constexpr float SunRadius = 0.27f;

void MAtmosphere::RegisterComponents(MComponentRegistry& Types)
{
    Types.Register<FSkyComponent>();
    Types.Register<FFogComponent>();
}

void MAtmosphere::RegisterSubsystem(MComponentRegistry& Types)
{
    Types.RegisterSubsystem<MAtmosphere>({
        .Group = ETickGroup::Late,
        .UsedWith = {&FReflection::GetStruct<FSkyComponent>(), &FReflection::GetStruct<FFogComponent>()},
        .bInEditor = true,
    });
}

void MAtmosphere::AddToView(MWorld& World, FSceneView& View)
{
    AddSky(World, View);
    AddFog(World, View);
}

void MAtmosphere::AddSky(MWorld& World, FSceneView& View)
{
    const FFoundSky Found = FindSky(World);
    LogProblem(GetProblem(World, Found), SkyProblem);
    if (!Found.Sky.IsValid())
    {
        return;
    }
    const FSkyComponent& Sky = Found.Sky.GetComponent<FSkyComponent>();
    const FDirectionalLightComponent& Sun = Found.Sky.GetComponent<FDirectionalLightComponent>();
    const FTransform& Place = Found.Sky.GetComponent<FTransformComponent>().World;
    View.Sky = FRenderSky{.Height = (View.Eye.Z - Place.Location.Z) / CentimetersPerKilometer,
        .AirDensity = Sky.AirDensity,
        .Haze = Sky.Haze,
        .GroundColor = FLinearColor::FromColor(Sky.GroundColor),
        .bShowGround = Sky.bShowGround,
        .bFadeDistance = Sky.bFadeDistance};

    // The sun shines through the sky, which gives the light from all around
    View.SkyLight = FLinearColor();
    View.SunDirection = Place.Rotation.RotateVector(FVector::Forward());
    View.SunLight = FLinearColor::FromColor(Sun.Color) * Sun.Illuminance;
    View.Shadows = Sun.Shadows;
    View.bSunShadows = Sun.bCastShadows && Sun.Illuminance > 0.0f && IsSunUp(View.SunDirection, View.Sky.GetValue());
}

void MAtmosphere::AddFog(MWorld& World, FSceneView& View)
{
    int32 Count = 0;
    World.Each<FFogComponent, FTransformComponent>([&Count, &View](MEntity Entity, const FFogComponent& Fog, const FTransformComponent& Place)
    {
        if (!Entity.IsActive())
        {
            return;
        }
        ++Count;
        if (View.Fog.IsSet() && View.Fog.GetValue().Visibility <= Fog.Visibility)
        {
            return;
        }
        View.Fog = FRenderFog{.Above = View.Eye.Z - Place.World.Location.Z,
            .Visibility = Fog.Visibility,
            .Height = Fog.Height,
            .Color = FLinearColor::FromColor(Fog.Color),
            .bLightShafts = Fog.bLightShafts};
    });
    LogProblem(Count > 1 ? "The scene has several fogs; only the thickest shows. Turn the others off or remove them." : FStringView(),
        FogProblem);
}

void MAtmosphere::LogProblem(FStringView Now, FStringView& Last)
{
    if (Now == Last)
    {
        return;
    }
    Last = Now;
    if (!Now.IsEmpty())
    {
        FLog::Warning(LogAtmosphere, "{}", Now);
    }
}

MAtmosphere::FFoundSky MAtmosphere::FindSky(MWorld& World)
{
    FFoundSky Found;
    float Brightest = -1.0f;
    World.Each<FSkyComponent, FTransformComponent>([&Found, &Brightest](MEntity Entity, const FSkyComponent&, const FTransformComponent&)
    {
        if (!Entity.IsActive())
        {
            return;
        }
        const FDirectionalLightComponent* const Sun = Entity.FindComponent<FDirectionalLightComponent>();
        if (Sun == nullptr)
        {
            ++Found.WithoutSun;
            return;
        }
        ++Found.Count;
        if (Sun->Illuminance > Brightest)
        {
            Brightest = Sun->Illuminance;
            Found.Sky = Entity;
        }
    });
    return Found;
}

FStringView MAtmosphere::GetProblem(MWorld& World, const FFoundSky& Found)
{
    if (Found.WithoutSun > 0)
    {
        return "A Sky has no Directional Light on its entity, so it does not show. Add one: it is the sun of the sky.";
    }
    if (Found.Count > 1)
    {
        return "The scene has several skies; only the one with the brightest sun shows. Turn the others off or remove them.";
    }
    bool bSkyLight = false;
    World.Each<FSkyLightComponent>([&bSkyLight](MEntity Entity, const FSkyLightComponent&)
    {
        bSkyLight = bSkyLight || Entity.IsActive();
    });
    return Found.Count == 1 && bSkyLight
        ? "The scene has a Sky, which lights it from all around, so its Sky Light does nothing. Remove the Sky Light."
        : FStringView();
}

bool MAtmosphere::IsSunUp(const FVector& Direction, const FRenderSky& Sky)
{
    // From high up, the planet's edge lies below the horizon
    const float Edge = -FMath::RadiansToDegrees(FMath::Acos(Sky.PlanetRadius / (Sky.PlanetRadius + FMath::Max(Sky.Height, 0.0f))));
    const float Sun = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(-Direction.GetSafeNormal().Z, -1.0f, 1.0f)));
    return Sun + SunRadius > Edge;
}

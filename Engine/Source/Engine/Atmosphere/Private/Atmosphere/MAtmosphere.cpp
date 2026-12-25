#include "Atmosphere/MAtmosphere.h"

#include "Atmosphere/Components/AtmosphereComponents.h"
#include "Components/Data/Components.h"
#include "Components/MComponentRegistry.h"
#include "Rendering/RenderingTypes.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogAtmosphere = FLogCategory("Atmosphere");

static constexpr float CentimetersPerKilometer = 100000.0f;

// Half the width of the sun in the sky, and of the real moon, in degrees
static constexpr float SunRadius = 0.27f;
static constexpr float MoonRadius = 0.26f;

// The least share of a full moon's light that casts shadows
static constexpr float LeastShadowShare = 0.001f;

void MAtmosphere::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.UsedWith = {&FReflection::GetStruct<FSkyComponent>(), &FReflection::GetStruct<FStarsComponent>(),
        &FReflection::GetStruct<FMoonComponent>(), &FReflection::GetStruct<FCloudsComponent>(),
        &FReflection::GetStruct<FFogComponent>(), &FReflection::GetStruct<FWindComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<MAtmosphere>(MoveTemp(Type));
}

void MAtmosphere::AddToView(MWorld& World, FSceneView& View)
{
    AddSky(World, View);
    AddNight(World, View);
    AddClouds(World, View);
    AddFog(World, View);
    AddWind(World, View);
}

void MAtmosphere::OnUpdate(MWorld& World, float DeltaTime)
{
    bool bFound = false;
    World.Each<FCloudsComponent, FTransformComponent>([this, &bFound, DeltaTime](MEntity Entity, const FCloudsComponent& Clouds, const FTransformComponent& Place)
    {
        if (Entity.IsActive() && !bFound)
        {
            bFound = true;
            const FVector Forward = Place.World.Rotation.RotateVector(FVector::Forward());
            CloudDrift = CloudDrift + FVector2(Forward.X, Forward.Y).GetSafeNormal() * (Clouds.Wind * DeltaTime);
        }
    });
    if (const TOptional<FRenderWind> Wind = FindWind(World); Wind.IsSet())
    {
        WindDrift = WindDrift + Wind.GetValue().Direction * (Wind.GetValue().Speed * DeltaTime);
        WindTime += DeltaTime;
        WindTime -= WindTime >= FRenderWind::TimeAround ? FRenderWind::TimeAround : 0.0f;
    }
}

void MAtmosphere::OnOriginShifted(MWorld&, const FVector& Offset)
{
    CloudDrift = CloudDrift - FVector2(Offset.X, Offset.Y);
    WindDrift = WindDrift - FVector2(Offset.X, Offset.Y);
    WindOrigin = WindOrigin - FVector2(Offset.X, Offset.Y);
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
    View.SunDirection = Place.Rotation.RotateVector(FVector::Forward());
    View.SunLight = FLinearColor::FromColor(Sun.Color) * Sun.Illuminance;
    FRenderSky Seen;
    Seen.SunDirection = View.SunDirection;
    Seen.SunLight = View.SunLight;
    Seen.Height = (View.Eye.Z - Place.Location.Z) / CentimetersPerKilometer;
    Seen.AirDensity = Sky.AirDensity;
    Seen.Haze = Sky.Haze;
    Seen.GroundColor = FLinearColor::FromColor(Sky.GroundColor);
    Seen.bShowGround = Sky.bShowGround;
    Seen.bFadeDistance = Sky.bFadeDistance;
    View.Sky = Seen;

    // The sun shines through the sky, which gives the light from all around
    View.SkyLight = FLinearColor();
    View.Shadows = Sun.Shadows;
    View.bSunShadows = Sun.bCastShadows && Sun.Illuminance > 0.0f;
}

void MAtmosphere::AddNight(MWorld& World, FSceneView& View)
{
    FRenderSky* const Sky = View.Sky.IsSet() ? &View.Sky.GetValue() : nullptr;
    int32 Stars = 0;
    int32 Moons = 0;
    World.Each<FStarsComponent, FTransformComponent>([&Stars, Sky](MEntity Entity, const FStarsComponent& Found, const FTransformComponent& Place)
    {
        if (Entity.IsActive() && ++Stars == 1 && Sky != nullptr)
        {
            FRenderStars Seen;
            Seen.Rotation = Place.World.Rotation;
            Seen.Brightness = Found.Brightness;
            Seen.MilkyWay = Found.MilkyWay;
            Sky->Stars = Seen;
        }
    });
    World.Each<FMoonComponent, FTransformComponent>([&Moons, Sky](MEntity Entity, const FMoonComponent& Found, const FTransformComponent& Place)
    {
        if (Entity.IsActive() && ++Moons == 1 && Sky != nullptr)
        {
            FRenderMoon Seen;
            Seen.Rotation = Place.World.Rotation;
            Seen.Size = Found.Size;
            Seen.Light = FLinearColor::FromColor(Found.Color) * Found.Illuminance;
            Sky->Moon = Seen;
        }
    });
    LogProblem(GetNightProblem(Stars, Moons, Sky != nullptr), NightProblem);
    if (Sky != nullptr && !IsUp(View.SunDirection, SunRadius, *Sky))
    {
        UseMoonlight(View, *Sky);
    }
}

void MAtmosphere::UseMoonlight(FSceneView& View, FRenderSky& Sky)
{
    const bool bShadows = View.bSunShadows;
    View.bSunShadows = false;
    if (!Sky.Moon.IsSet())
    {
        return;
    }
    const FRenderMoon& Moon = Sky.Moon.GetValue();
    const FVector Direction = Moon.Rotation.RotateVector(FVector::Forward());
    if (!IsUp(Direction, MoonRadius * Moon.Size, Sky))
    {
        return;
    }

    // Opposite the sun it is full, and a half moon gives a tenth of its light, as the real one does
    const float Lit = 0.5f - 0.5f * FVector::DotProduct(Sky.SunDirection.GetSafeNormal(), Direction);
    const float Share = FMath::Pow(FMath::Clamp(Lit, 0.0f, 1.0f), 3.3f);
    Sky.bMoonlight = true;
    View.SunDirection = Direction;
    View.SunLight = Moon.Light * Share;
    View.bSunShadows = bShadows && Share > LeastShadowShare;
}

void MAtmosphere::AddClouds(MWorld& World, FSceneView& View)
{
    FRenderSky* const Sky = View.Sky.IsSet() ? &View.Sky.GetValue() : nullptr;
    int32 Count = 0;
    World.Each<FCloudsComponent, FTransformComponent>([this, &Count, &View, Sky](MEntity Entity, const FCloudsComponent& Clouds, const FTransformComponent& Place)
    {
        if (!Entity.IsActive() || ++Count > 1 || Sky == nullptr)
        {
            return;
        }
        FRenderClouds Seen;
        Seen.Coverage = Clouds.Coverage;
        Seen.Density = Clouds.Density;
        Seen.Size = Clouds.Size;
        Seen.Bottom = Sky->Height + (Place.World.Location.Z + Clouds.Height - View.Eye.Z) / CentimetersPerKilometer;
        Seen.Thickness = Clouds.Thickness / CentimetersPerKilometer;
        Seen.Place = (FVector2(View.Eye.X, View.Eye.Y) - CloudDrift) * (1.0f / CentimetersPerKilometer);
        Seen.bCastShadows = Clouds.bCastShadows;
        Sky->Clouds = Seen;
    });
    FStringView Problem;
    if (Count > 0 && Sky == nullptr)
    {
        Problem = "The scene has Clouds but no Sky, so they do not show. Add the Sky prefab of the Atmosphere module.";
    }
    else if (Count > 1)
    {
        Problem = "The scene has several Clouds; only the first shows. Turn the others off or remove them.";
    }
    LogProblem(Problem, CloudProblem);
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
        FRenderFog Seen;
        Seen.Above = View.Eye.Z - Place.World.Location.Z;
        Seen.Visibility = Fog.Visibility;
        Seen.Height = Fog.Height;
        Seen.Color = FLinearColor::FromColor(Fog.Color);
        Seen.bLightShafts = Fog.bLightShafts;
        View.Fog = Seen;
    });
    LogProblem(Count > 1 ? "The scene has several fogs; only the thickest shows. Turn the others off or remove them." : FStringView(),
        FogProblem);
}

void MAtmosphere::AddWind(MWorld& World, FSceneView& View)
{
    View.Wind = FindWind(World);
    int32 Count = 0;
    const MEntity Found = FindWindEntity(World, Count);
    FStringView Problem;
    if (Count > 1)
    {
        Problem = "The scene has several Winds; only the first blows. Turn the others off or remove them.";
    }
    else if (Found.IsValid() && !View.Wind.IsSet() && Found.GetComponent<FWindComponent>().Speed > 0.0f)
    {
        Problem = "The Wind points straight up or down, so it does not blow. Turn its entity to point along the ground.";
    }
    LogProblem(Problem, WindProblem);
}

TOptional<FRenderWind> MAtmosphere::FindWind(MWorld& World) const
{
    int32 Count = 0;
    const MEntity Found = FindWindEntity(World, Count);
    if (!Found.IsValid())
    {
        return {};
    }
    const FWindComponent& Wind = Found.GetComponent<FWindComponent>();
    const FVector Forward = Found.GetComponent<FTransformComponent>().World.Rotation.RotateVector(FVector::Forward());
    const FVector2 Along = FVector2(Forward.X, Forward.Y);
    if (Wind.Speed <= 0.0f || Along.Length() < 1.0e-3f)
    {
        return {};
    }
    FRenderWind Blows;
    Blows.Direction = Along.GetSafeNormal();
    Blows.Drift = WindDrift;
    Blows.Origin = WindOrigin;
    Blows.Speed = Wind.Speed;
    Blows.Gusts = FMath::Clamp(Wind.Gusts, 0.0f, 1.0f);
    Blows.GustSize = FMath::Max(Wind.GustSize, 1.0f);
    Blows.Time = WindTime;
    return Blows;
}

MEntity MAtmosphere::FindWindEntity(MWorld& World, int32& OutCount)
{
    MEntity Found;
    OutCount = 0;
    World.Each<FWindComponent, FTransformComponent>([&Found, &OutCount](MEntity Entity, const FWindComponent&, const FTransformComponent&)
    {
        if (Entity.IsActive() && ++OutCount == 1)
        {
            Found = Entity;
        }
    });
    return Found;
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

FStringView MAtmosphere::GetNightProblem(int32 Stars, int32 Moons, bool bSky)
{
    if (Stars + Moons > 0 && !bSky)
    {
        return "The scene has Stars or a Moon but no Sky, so they do not show. Add the Sky prefab of the Atmosphere module.";
    }
    return Stars > 1 || Moons > 1
        ? "The scene has several Stars or Moons; only the first of each shows. Turn the others off or remove them."
        : FStringView();
}

bool MAtmosphere::IsUp(const FVector& Direction, float Radius, const FRenderSky& Sky)
{
    // From high up, the planet's edge lies below the horizon
    const float Edge = -FMath::RadiansToDegrees(FMath::Acos(Sky.PlanetRadius / (Sky.PlanetRadius + FMath::Max(Sky.Height, 0.0f))));
    const float Elevation = FMath::RadiansToDegrees(FMath::Asin(FMath::Clamp(-Direction.GetSafeNormal().Z, -1.0f, 1.0f)));
    return Elevation + Radius > Edge;
}

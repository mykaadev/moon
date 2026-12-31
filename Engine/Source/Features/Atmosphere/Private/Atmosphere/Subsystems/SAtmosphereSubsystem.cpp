#include "Atmosphere/Subsystems/SAtmosphereSubsystem.h"

#include "Atmosphere/Components/CCloudsComponent.h"
#include "Atmosphere/Components/CFogComponent.h"
#include "Atmosphere/Components/CMoonComponent.h"
#include "Atmosphere/Components/CPlantPusherComponent.h"
#include "Atmosphere/Components/CSkyComponent.h"
#include "Atmosphere/Components/CStarsComponent.h"
#include "Atmosphere/Components/CWindComponent.h"
#include "Atmosphere/Components/CWindSourceComponent.h"
#include "Atmosphere/Libraries/LWindShapesLibrary.h"
#include "Atmosphere/Objects/MAirFlow.h"
#include "Atmosphere/Types/FPlantSettings.h"
#include "Atmosphere/Types/FWindSettings.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Rendering/Types/RenderingTypes.h"
#include "World/Components/CDirectionalLightComponent.h"
#include "World/Components/CSkyLightComponent.h"
#include "World/Components/CTransformComponent.h"
#include "World/Debug/Subsystems/SDebugDrawSubsystem.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Registries/MComponentRegistry.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FScenePlane.h"

static constexpr FLogCategory LogAtmosphere = FLogCategory("Atmosphere");

static constexpr float CentimetersPerKilometer = 100000.0f;

// Half the width of the sun in the sky, and of the real moon, in degrees
static constexpr float SunRadius = 0.27f;
static constexpr float MoonRadius = 0.26f;

// The least share of a full moon's light that casts shadows
static constexpr float LeastShadowShare = 0.001f;

SAtmosphereSubsystem::SAtmosphereSubsystem() = default;

SAtmosphereSubsystem::~SAtmosphereSubsystem() = default;

void SAtmosphereSubsystem::Initialize(MSession& Session)
{
    Jobs = Session.FindSubsystem<MJobSystem>();
}

void SAtmosphereSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Type.UsedWith = {&LReflectionLibrary::GetStruct<CSkyComponent>(), &LReflectionLibrary::GetStruct<CStarsComponent>(),
        &LReflectionLibrary::GetStruct<CMoonComponent>(), &LReflectionLibrary::GetStruct<CCloudsComponent>(),
        &LReflectionLibrary::GetStruct<CFogComponent>(), &LReflectionLibrary::GetStruct<CWindComponent>(),
        &LReflectionLibrary::GetStruct<CWindSourceComponent>(), &LReflectionLibrary::GetStruct<CPlantPusherComponent>()};
    Type.bInEditor = true;
    Types.RegisterSubsystem<SAtmosphereSubsystem>(MoveTemp(Type));
}

void SAtmosphereSubsystem::AddToView(MWorld& World, FSceneView& View) const
{
    AddSky(World, View);
    AddNight(World, View);
    AddClouds(World, View);
    AddFog(World, View);
    AddWind(World, View);
}

void SAtmosphereSubsystem::OnUpdate(MWorld& World, float DeltaTime)
{
    bool bFound = false;
    World.Each<CCloudsComponent, CTransformComponent>([this, &bFound, DeltaTime](FEntity Entity, const CCloudsComponent& Clouds, const CTransformComponent& Place)
    {
        if (Entity.IsActive() && !bFound)
        {
            bFound = true;
            const FVector Forward = Place.World.Rotation.RotateVector(FVector::Forward());
            CloudDrift = CloudDrift + FVector2(Forward.X, Forward.Y).GetSafeNormal() * (Clouds.Wind * DeltaTime);
        }
    });
    bool bPushed = false;
    World.Each<CPlantPusherComponent>([&bPushed](FEntity Entity, const CPlantPusherComponent&) { bPushed = bPushed || Entity.IsActive(); });
    SincePush = bPushed ? 0.0f : SincePush + DeltaTime;
    if (const TOptional<FRenderWind> Wind = FindOpenWind(World); Wind.IsSet())
    {
        MoveAir(World, Wind.GetValue(), DeltaTime);
        WindDrift = WindDrift + Wind.GetValue().Direction * (Wind.GetValue().Speed * DeltaTime);
        WindTime += DeltaTime;
        WindTime -= WindTime >= FRenderWind::TimeAround ? FRenderWind::TimeAround : 0.0f;
    }
    else
    {
        Air.Reset();
    }
}

void SAtmosphereSubsystem::MoveAir(MWorld& World, const FRenderWind& Wind, float DeltaTime)
{
    const TArrayView<const FWorldView> Views = World.GetViews().GetAll();
    const bool bBlows = Wind.Speed > 0.0f || !Wind.Sources.IsEmpty();
    if (World.GetSolids().IsEmpty() || !bBlows || Views.IsEmpty() || !LSceneLibrary::GetSettings<FWindSettings>(World).bFlowsAroundObstacles)
    {
        Air.Reset();
        return;
    }
    if (!Air.IsValid())
    {
        Air = MakeUnique<MAirFlow>(Jobs);
    }

    // The camera of a 2D scene may be anywhere before it, and what the wind blows at is on the plane
    const FScenePlane Plane = FScenePlane::Of(World);
    const FVector& Eye = Views[0].Eye;
    Air->Update(World.GetSolids(), Wind, Plane.bFlat ? Plane.FromPlane(Plane.ToPlane(Eye)) : Eye, DeltaTime);
}

void SAtmosphereSubsystem::OnOriginShifted(MWorld&, const FVector& Offset)
{
    CloudDrift = CloudDrift - FVector2(Offset.X, Offset.Y);
    WindDrift = WindDrift - FVector2(Offset.X, Offset.Y);
    WindOrigin = WindOrigin - Offset;
}

void SAtmosphereSubsystem::AddSky(MWorld& World, FSceneView& View) const
{
    const FFoundSky Found = FindSky(World);
    LogProblem(GetProblem(World, Found), SkyProblem);
    if (!Found.Sky.IsValid())
    {
        return;
    }
    const CSkyComponent& Sky = Found.Sky.GetComponent<CSkyComponent>();
    const CDirectionalLightComponent& Sun = Found.Sky.GetComponent<CDirectionalLightComponent>();
    const FTransform& Place = Found.Sky.GetComponent<CTransformComponent>().World;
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

void SAtmosphereSubsystem::AddNight(MWorld& World, FSceneView& View) const
{
    FRenderSky* const Sky = View.Sky.IsSet() ? &View.Sky.GetValue() : nullptr;
    int32 Stars = 0;
    int32 Moons = 0;
    World.Each<CStarsComponent, CTransformComponent>([&Stars, Sky](FEntity Entity, const CStarsComponent& Found, const CTransformComponent& Place)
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
    World.Each<CMoonComponent, CTransformComponent>([&Moons, Sky](FEntity Entity, const CMoonComponent& Found, const CTransformComponent& Place)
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

void SAtmosphereSubsystem::UseMoonlight(FSceneView& View, FRenderSky& Sky)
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
    const float Share = LMathLibrary::Pow(LMathLibrary::Clamp(Lit, 0.0f, 1.0f), 3.3f);
    Sky.bMoonlight = true;
    View.SunDirection = Direction;
    View.SunLight = Moon.Light * Share;
    View.bSunShadows = bShadows && Share > LeastShadowShare;
}

void SAtmosphereSubsystem::AddClouds(MWorld& World, FSceneView& View) const
{
    FRenderSky* const Sky = View.Sky.IsSet() ? &View.Sky.GetValue() : nullptr;
    int32 Count = 0;
    World.Each<CCloudsComponent, CTransformComponent>([this, &Count, &View, Sky](FEntity Entity, const CCloudsComponent& Clouds, const CTransformComponent& Place)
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

void SAtmosphereSubsystem::AddFog(MWorld& World, FSceneView& View) const
{
    int32 Count = 0;
    World.Each<CFogComponent, CTransformComponent>([&Count, &View](FEntity Entity, const CFogComponent& Fog, const CTransformComponent& Place)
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

void SAtmosphereSubsystem::AddWind(MWorld& World, FSceneView& View) const
{
    View.Wind = FindWind(World);
    if (View.Wind.IsSet())
    {
        ChooseNear(World, View.Eye, View.Wind.GetValue());
    }
    int32 Count = 0;
    const FEntity Found = FindWindEntity(World, Count);
    FStringView Problem;
    if (Count > 1)
    {
        Problem = "The scene has several Winds; only the first blows. Turn the others off or remove them.";
    }
    else if (Found.IsValid() && Found.GetComponent<CWindComponent>().Speed > 0.0f && GetWindAlong(Found) == FVector2())
    {
        Problem = "The Wind points straight up or down, so it does not blow. Turn its entity to point along the ground.";
    }
    LogProblem(Problem, WindProblem);
}

void SAtmosphereSubsystem::AddDebugShapes(MWorld& World, const SDebugDrawSubsystem& Debug, float, TArray<FDebugShape>& Out) const
{
    if (!Debug.IsShown(LWindShapesLibrary::Category))
    {
        return;
    }
    if (const TOptional<FRenderWind> Wind = FindOpenWind(World); Wind.IsSet())
    {
        for (const FRenderWindSource& Source : Wind.GetValue().Sources)
        {
            LWindShapesLibrary::AddSource(Out, Source);
        }
    }
}

TOptional<FRenderWind> SAtmosphereSubsystem::FindWind(MWorld& World) const
{
    TOptional<FRenderWind> Wind = FindOpenWind(World);
    if (Wind.IsSet() && Air.IsValid())
    {
        Air->AddTo(Wind.GetValue());
    }
    return Wind;
}

TOptional<FRenderWind> SAtmosphereSubsystem::FindOpenWind(MWorld& World) const
{
    FRenderWind Blows;
    Blows.Drift = WindDrift;
    Blows.Origin = WindOrigin;
    Blows.Time = WindTime;
    int32 Count = 0;
    if (const FEntity Found = FindWindEntity(World, Count); Found.IsValid() && GetWindAlong(Found) != FVector2())
    {
        const CWindComponent& Wind = Found.GetComponent<CWindComponent>();
        Blows.Direction = GetWindAlong(Found);
        Blows.Speed = LMathLibrary::Max(Wind.Speed, 0.0f);
        Blows.Gusts = LMathLibrary::Clamp(Wind.Gusts, 0.0f, 1.0f);
        Blows.GustSize = LMathLibrary::Max(Wind.GustSize, 1.0f);
    }
    World.Each<CWindSourceComponent, CTransformComponent>([&Blows](FEntity Entity, const CWindSourceComponent& Source, const CTransformComponent& Place)
    {
        if (Entity.IsActive() && Source.Speed > 0.0f && Source.Radius > 0.0f)
        {
            FRenderWindSource& Seen = Blows.Sources.Emplace();
            Seen.Place = Place.World.Location;
            Seen.Radius = Source.Radius;
            Seen.Direction = Place.World.Rotation.RotateVector(Source.Flow == EWindFlow::Around ? FVector::Up() : FVector::Forward());
            Seen.Speed = Source.Speed;
            Seen.Flow = Source.Flow;
        }
    });

    // What was pushed aside needs time to stand up again, without a wind too
    const bool bAny = Blows.Speed > 0.0f || !Blows.Sources.IsEmpty() || SincePush < FRenderWind::PushLasts;
    return bAny ? TOptional<FRenderWind>(MoveTemp(Blows)) : TOptional<FRenderWind>();
}

void SAtmosphereSubsystem::ChooseNear(MWorld& World, const FVector& Eye, FRenderWind& Wind)
{
    const auto IsNearer = [&Eye](const auto& One, const auto& Other)
    {
        return (One.Place - Eye).Length() - One.Radius < (Other.Place - Eye).Length() - Other.Radius;
    };
    if (Wind.Sources.Num() > FRenderWind::MaxSources)
    {
        Wind.Sources.Sort(IsNearer);
        Wind.Sources.SetNum(FRenderWind::MaxSources);
    }
    Wind.PushRange = LSceneLibrary::GetSettings<FPlantSettings>(World).GiveWayWithin;
    World.Each<CPlantPusherComponent, CTransformComponent>([&Wind, &Eye](FEntity Entity, const CPlantPusherComponent& Pusher, const CTransformComponent& Place)
    {
        if (Pusher.Radius > 0.0f && (Place.World.Location - Eye).Length() < Wind.PushRange + Pusher.Radius && Entity.IsActive())
        {
            FRenderPusher& Seen = Wind.Pushers.Emplace();
            Seen.Place = Place.World.Location;
            Seen.Radius = Pusher.Radius;
        }
    });
    if (Wind.Pushers.Num() > FRenderWind::MaxPushers)
    {
        Wind.Pushers.Sort(IsNearer);
        Wind.Pushers.SetNum(FRenderWind::MaxPushers);
    }
}

FVector2 SAtmosphereSubsystem::GetWindAlong(FEntity Wind)
{
    const FVector Forward = Wind.GetComponent<CTransformComponent>().World.Rotation.RotateVector(FVector::Forward());
    const FVector2 Along = FVector2(Forward.X, Forward.Y);
    return Along.Length() < 1.0e-3f ? FVector2() : Along.GetSafeNormal();
}

FEntity SAtmosphereSubsystem::FindWindEntity(MWorld& World, int32& OutCount)
{
    FEntity Found;
    OutCount = 0;
    World.Each<CWindComponent, CTransformComponent>([&Found, &OutCount](FEntity Entity, const CWindComponent&, const CTransformComponent&)
    {
        if (Entity.IsActive() && ++OutCount == 1)
        {
            Found = Entity;
        }
    });
    return Found;
}

void SAtmosphereSubsystem::LogProblem(FStringView Now, FStringView& Last)
{
    if (Now == Last)
    {
        return;
    }
    Last = Now;
    if (!Now.IsEmpty())
    {
        LLogLibrary::Warning(LogAtmosphere, "{}", Now);
    }
}

SAtmosphereSubsystem::FFoundSky SAtmosphereSubsystem::FindSky(MWorld& World)
{
    FFoundSky Found;
    float Brightest = -1.0f;
    World.Each<CSkyComponent, CTransformComponent>([&Found, &Brightest](FEntity Entity, const CSkyComponent&, const CTransformComponent&)
    {
        if (!Entity.IsActive())
        {
            return;
        }
        const CDirectionalLightComponent* const Sun = Entity.FindComponent<CDirectionalLightComponent>();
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

FStringView SAtmosphereSubsystem::GetProblem(MWorld& World, const FFoundSky& Found)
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
    World.Each<CSkyLightComponent>([&bSkyLight](FEntity Entity, const CSkyLightComponent&)
    {
        bSkyLight = bSkyLight || Entity.IsActive();
    });
    return Found.Count == 1 && bSkyLight
        ? "The scene has a Sky, which lights it from all around, so its Sky Light does nothing. Remove the Sky Light."
        : FStringView();
}

FStringView SAtmosphereSubsystem::GetNightProblem(int32 Stars, int32 Moons, bool bSky)
{
    if (Stars + Moons > 0 && !bSky)
    {
        return "The scene has Stars or a Moon but no Sky, so they do not show. Add the Sky prefab of the Atmosphere module.";
    }
    return Stars > 1 || Moons > 1
        ? "The scene has several Stars or Moons; only the first of each shows. Turn the others off or remove them."
        : FStringView();
}

bool SAtmosphereSubsystem::IsUp(const FVector& Direction, float Radius, const FRenderSky& Sky)
{
    // From high up, the planet's edge lies below the horizon
    const float Edge = -LMathLibrary::RadiansToDegrees(LMathLibrary::Acos(Sky.PlanetRadius / (Sky.PlanetRadius + LMathLibrary::Max(Sky.Height, 0.0f))));
    const float Elevation = LMathLibrary::RadiansToDegrees(LMathLibrary::Asin(LMathLibrary::Clamp(-Direction.GetSafeNormal().Z, -1.0f, 1.0f)));
    return Elevation + Radius > Edge;
}

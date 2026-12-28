#pragma once

#include "Core/CoreMinimal.h"
#include "Rendering/Types/RenderingTypes.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/FEntity.h"

// Gives each world view its sky, night, clouds, fog and wind, and logs once what stops them
class SAtmosphereSubsystem final : public SSubsystem
{
public: // Functions
    /** Constructor */
    SAtmosphereSubsystem();

    /** Waits for the step of the air that runs */
    ~SAtmosphereSubsystem() override;

    /** Registers the subsystem that worlds with any of them make, in games and editors */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds what shares the work of the air among threads */
    void Initialize(class MSession& Session) override;

    /** Puts World's sky, sun and fog into View; leaves View alone without them */
    void AddToView(class MWorld& World, struct FSceneView& View) override;

    /** Moves the clouds of World and the gusts of its wind, and lets the wind flow around what is solid */
    void OnUpdate(class MWorld& World, float DeltaTime) override;

    /** Keeps the clouds and the gusts of World in their places over the level */
    void OnOriginShifted(class MWorld& World, const FVector& Offset) override;

    /** Adds the wind sources of World to Out while Debug shows them */
    void AddDebugShapes(class MWorld& World, const class SDebugDrawSubsystem& Debug, float Alpha, TArray<struct FDebugShape>& Out) const override;

    /** The wind that blows in World now, with all its sources but nothing that pushes plants; unset for none */
    [[nodiscard]] TOptional<FRenderWind> FindWind(class MWorld& World) const;

private: // Types
    /** The sky that shows, and what else the scene has */
    struct FFoundSky final
    {
        /** The entity of the sky with the brightest sun; none without one */
        FEntity Sky;

        /** The active skies with a sun, and those without */
        int32 Count = 0;
        int32 WithoutSun = 0;
    };

private: // Functions
    /** Puts World's sky and its sun into View */
    void AddSky(class MWorld& World, struct FSceneView& View);

    /** Puts World's stars and its moon into the sky of View */
    void AddNight(class MWorld& World, struct FSceneView& View);

    /** Lights View by the moon of Sky while that is up, its sun being down */
    static void UseMoonlight(struct FSceneView& View, struct FRenderSky& Sky);

    /** Puts World's clouds into the sky of View */
    void AddClouds(class MWorld& World, struct FSceneView& View);

    /** Puts World's fog into View */
    void AddFog(class MWorld& World, struct FSceneView& View);

    /** Puts World's wind into View */
    void AddWind(class MWorld& World, struct FSceneView& View);

    /** Lets Wind flow around the colliders of World for DeltaTime seconds, near the eye that saw it last */
    void MoveAir(class MWorld& World, const FRenderWind& Wind, float DeltaTime);

    /** The wind of World, as if nothing stood in its way */
    [[nodiscard]] TOptional<FRenderWind> FindOpenWind(class MWorld& World) const;

    /** Leaves Wind the sources that are nearest to Eye, and adds what pushes the plants there */
    static void ChooseNear(class MWorld& World, const FVector& Eye, FRenderWind& Wind);

    /** The way Wind blows along the ground, of length 1; zero when it points straight up or down */
    [[nodiscard]] static FVector2 GetWindAlong(FEntity Wind);

    /** The first active wind of World, and how many there are */
    [[nodiscard]] static FEntity FindWindEntity(class MWorld& World, int32& OutCount);

    /** Logs Now when it is not what Last holds, which then holds it; empty for no problem */
    static void LogProblem(FStringView Now, FStringView& Last);

    /** Finds World's sky */
    [[nodiscard]] static FFoundSky FindSky(class MWorld& World);

    /** What keeps a sky of World from working, or lights it twice */
    [[nodiscard]] static FStringView GetProblem(class MWorld& World, const FFoundSky& Found);

    /** What keeps the active Stars and Moons, as many as given, from showing; empty when nothing does */
    [[nodiscard]] static FStringView GetNightProblem(int32 Stars, int32 Moons, bool bSky);

    /** True while a sun or moon is above the planet's edge, seen from the eye's height in Sky */
    [[nodiscard]] static bool IsUp(const FVector& Direction, float Radius, const struct FRenderSky& Sky);

private: // Variables
    /** How far the wind has moved the clouds, in centimeters */
    FVector2 CloudDrift;

    /** How far the wind has moved its gusts, how far the world's origin moved, in centimeters, and the time of its swings */
    FVector2 WindDrift;
    FVector WindOrigin;
    float WindTime = 0.0f;

    /** The wind around what is solid; null while nothing blows, and in scenes that turn it off */
    TUniquePtr<class MAirFlow> Air;

    /** Shares the work of the air among threads; may be null */
    class MJobSystem* Jobs = nullptr;

    /** Where the first view of the last frame looked from; unset before one did */
    TOptional<FVector> AirEye;
    bool bNewAirEye = true;

    /** How long ago something pushed plants aside, in seconds */
    float SincePush = FRenderWind::PushLasts;

    /** The last logged problem of the sky, night, clouds, fog and wind, so each logs once */
    FStringView SkyProblem;
    FStringView NightProblem;
    FStringView CloudProblem;
    FStringView FogProblem;
    FStringView WindProblem;
};

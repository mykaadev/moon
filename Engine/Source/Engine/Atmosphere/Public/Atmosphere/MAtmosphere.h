#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"
#include "World/MSubsystem.h"

// Gives each view of a world its sky, its night, its clouds and its fog: the Sky with the brightest sun on its own entity,
// the Stars and the Moon, the Clouds, which the wind moves while the game runs, and the thickest Fog, in games and editors.
// At night the Moon lights the view in place of the sun. Logs once what keeps them from working
//
//     MAtmosphere::RegisterComponents(Types); // the module does these at startup
//     MAtmosphere::RegisterSubsystem(Types);
class MAtmosphere final : public MSubsystem
{
public: // Functions
    /** Registers the components of the sky, the night, the clouds and the fog with Types, so scenes save them and Details edits them */
    static void RegisterComponents(class MComponentRegistry& Types);

    /** Registers the subsystem that worlds with any of them make, in games and editors */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Puts World's sky and its sun into View, in place of the sun and the sky light View has, and World's fog; leaves View alone without either */
    void AddToView(class MWorld& World, struct FSceneView& View) override;

    /** Moves the clouds of World with their wind */
    void OnUpdate(class MWorld& World, float DeltaTime) override;

    /** Keeps the clouds of World in their places over the level */
    void OnOriginShifted(class MWorld& World, const FVector& Offset) override;

private: // Types
    /** The sky that shows, and what else the scene has */
    struct FFoundSky final
    {
        /** The entity of the sky with the brightest sun; none without one */
        MEntity Sky;

        /** The active skies with a sun, and those without */
        int32 Count = 0;
        int32 WithoutSun = 0;
    };

private: // Functions
    /** Puts World's sky and its sun into View */
    void AddSky(class MWorld& World, struct FSceneView& View);

    /** Puts World's stars and its moon into the sky of View, and lights View by the moon while the sun is down */
    void AddNight(class MWorld& World, struct FSceneView& View);

    /** Lights View by the moon of Sky while that is up, its sun being down; with neither there are no shadows */
    static void UseMoonlight(struct FSceneView& View, struct FRenderSky& Sky);

    /** Puts World's clouds into the sky of View */
    void AddClouds(class MWorld& World, struct FSceneView& View);

    /** Puts World's fog into View */
    void AddFog(class MWorld& World, struct FSceneView& View);

    /** Logs Now when it is not what Last holds, which then holds it; empty for no problem */
    static void LogProblem(FStringView Now, FStringView& Last);

    /** Finds World's sky */
    [[nodiscard]] static FFoundSky FindSky(class MWorld& World);

    /** What keeps a sky of World from working, or lights it twice, given what was Found; empty when nothing does */
    [[nodiscard]] static FStringView GetProblem(class MWorld& World, const FFoundSky& Found);

    /** What keeps the active Stars and Moons, as many as given, from showing; empty when nothing does */
    [[nodiscard]] static FStringView GetNightProblem(int32 Stars, int32 Moons, bool bSky);

    /** True while some of a sun or a moon stands above the planet's edge, seen from the eye's height in Sky: its light travels along
     *  Direction, and Radius is half its width in degrees */
    [[nodiscard]] static bool IsUp(const FVector& Direction, float Radius, const struct FRenderSky& Sky);

private: // Variables
    /** How far the wind has moved the clouds, in centimeters: a distance, so a new wind does not make them jump */
    FVector2 CloudDrift;

    /** The last problem logged of the sky, of the stars and the moon, of the clouds, and of the fog, so each is logged once */
    FStringView SkyProblem;
    FStringView NightProblem;
    FStringView CloudProblem;
    FStringView FogProblem;
};

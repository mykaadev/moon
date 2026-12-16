#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"
#include "World/MSubsystem.h"

// Gives each view of a world its sky and its fog: the Sky with the brightest sun on its own entity, and the
// thickest Fog, in games and editors. Logs once what keeps them from working
//
//     MAtmosphere::RegisterComponents(Types); // the module does these at startup
//     MAtmosphere::RegisterSubsystem(Types);
class MAtmosphere final : public MSubsystem
{
public: // Functions
    /** Registers the components of the sky and the fog with Types, so scenes save them and Details edits them */
    static void RegisterComponents(class MComponentRegistry& Types);

    /** Registers the subsystem that worlds with a sky or a fog make, in games and editors */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Puts World's sky and its sun into View, in place of the sun and the sky light View has, and World's fog; leaves View alone without either */
    void AddToView(class MWorld& World, struct FSceneView& View) override;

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

    /** Puts World's fog into View */
    void AddFog(class MWorld& World, struct FSceneView& View);

    /** Logs Now when it is not what Last holds, which then holds it; empty for no problem */
    static void LogProblem(FStringView Now, FStringView& Last);

    /** Finds World's sky */
    [[nodiscard]] static FFoundSky FindSky(class MWorld& World);

    /** What keeps a sky of World from working, or lights it twice, given what was Found; empty when nothing does */
    [[nodiscard]] static FStringView GetProblem(class MWorld& World, const FFoundSky& Found);

    /** True while some of a sun whose light travels along Direction stands above the planet's edge, seen from the eye's height in Sky */
    [[nodiscard]] static bool IsSunUp(const FVector& Direction, const struct FRenderSky& Sky);

private: // Variables
    /** The last problem logged of the sky and of the fog, so each is logged once */
    FStringView SkyProblem;
    FStringView FogProblem;
};

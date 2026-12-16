#pragma once

#include "CoreMinimal.h"
#include "World/MEntity.h"
#include "World/MSubsystem.h"

// Gives each view of a world its sky: the Sky with the brightest sun on its own entity, in games and
// editors. Logs once what keeps a sky from working
//
//     MAtmosphere::RegisterComponents(Types); // the module does these at startup
//     MAtmosphere::RegisterSubsystem(Types);
class MAtmosphere final : public MSubsystem
{
public: // Functions
    /** Registers the sky's component with Types, so scenes save it and Details edits it */
    static void RegisterComponents(class MComponentRegistry& Types);

    /** Registers the subsystem that worlds with a sky make, in games and editors */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Puts World's sky and its sun into View, in place of the sun and the sky light View has; leaves View alone without a sky */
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
    /** Finds World's sky */
    [[nodiscard]] static FFoundSky FindSky(class MWorld& World);

    /** What keeps a sky of World from working, or lights it twice, given what was Found; empty when nothing does */
    [[nodiscard]] static FStringView GetProblem(class MWorld& World, const FFoundSky& Found);

    /** True while some of a sun whose light travels along Direction stands above the planet's edge, seen from the eye's height in Sky */
    [[nodiscard]] static bool IsSunUp(const FVector& Direction, const struct FRenderSky& Sky);

private: // Variables
    /** The last problem logged, so it is logged once */
    FStringView Problem;
};

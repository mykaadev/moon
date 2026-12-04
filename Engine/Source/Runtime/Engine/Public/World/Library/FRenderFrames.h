#pragma once

#include "CoreMinimal.h"
#include "World/Data/FRenderFrame.h"

// Builds a world's render frame: the plain data that rendering reads instead of the world
class FRenderFrames final
{
public: // Functions
    FRenderFrames() = delete;

    /** World as it looks this frame, blended Alpha of the way from the last step to this one, with Debug's shapes when Debug is not null */
    [[nodiscard]] static FRenderFrame Build(class MWorld& World, float Alpha, const class MDebugDraw* Debug);

    /** Lights View with World's active lights: the brightest sun, and every sky light added to its sky. False when World has no active light, and View is left as it was */
    static bool AddLights(class MWorld& World, FSceneView& View);

    /** Gives View the exposure and the tonemapper of Camera */
    static void CopyExposure(const struct FCameraComponent& Camera, FSceneView& View);
};

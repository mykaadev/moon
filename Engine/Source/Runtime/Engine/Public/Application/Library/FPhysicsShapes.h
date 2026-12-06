#pragma once

#include "CoreMinimal.h"

// Adds the shapes of a world's physics to a frame that is built, so drawing needs no physics
//
//     FRenderFrame Frame = FRenderFrames::Build(World, Alpha, Debug);
//     if (Debug != nullptr) { FPhysicsShapes::AddToFrame(*Debug, World, Alpha, Frame); }
class FPhysicsShapes final
{
public: // Functions
    FPhysicsShapes() = delete;

    /** Adds to Frame the colliders and joints of World that Debug shows, placed Alpha of the way to the latest step; a 3D shape makes the frame show its scene */
    static void AddToFrame(const class MDebugDraw& Debug, class MWorld& World, float Alpha, struct FRenderFrame& Frame);
};

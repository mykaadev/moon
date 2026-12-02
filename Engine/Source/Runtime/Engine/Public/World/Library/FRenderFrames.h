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
};

#pragma once

#include "CoreMinimal.h"
#include "Rendering/Data/FPostProcessScene.h"

// Makes what a post process reads the scene's depth with
class FPostProcessScenes final
{
public: // Functions
    FPostProcessScenes() = delete;

    /** What View's depth image, the texture Depth of Size pixels drawn aside by the share Shift of its size, shows */
    [[nodiscard]] static FPostProcessScene Make(const struct FSceneView& View, uint32 Depth, FVector2 Size, FVector2 Shift);
};

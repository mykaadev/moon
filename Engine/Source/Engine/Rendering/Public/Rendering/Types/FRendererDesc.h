#pragma once

#include "Core/CoreMinimal.h"

// How the renderer starts
struct FRendererDesc final
{
    /** True to check every GPU call with the Vulkan validation layer, if installed */
    bool bValidation = false;

    /** True to use only what every GPU of the engine has, as on one that cannot draw 3D, to test 2D games for those */
    bool bOnlyBase = false;
};

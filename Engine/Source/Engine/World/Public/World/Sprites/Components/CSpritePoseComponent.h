#pragma once

#include "Core/CoreMinimal.h"

// How the entity's sprite is bent, in place of its flat picture. What bends it sets this each frame, and it is never saved
struct CSpritePoseComponent final
{
    /** The pose, or null for the flat picture */
    TSharedPtr<const struct FSpritePose> Pose;
};

#pragma once

#include "CoreMinimal.h"

// What passes through a link of an animation blueprint: which sequence shows, and where the character looks
struct FAnimationOutput final
{
    /** The node whose sequence shows, by its place in the program; IndexNone for nothing new */
    int32 Play = IndexNone;

    /** Where the character looks on the plane of the scene; not set for where the Animator looks */
    TOptional<FVector2> Facing;
};

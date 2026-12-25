#pragma once

#include "CoreMinimal.h"

// Whether a sequence starts again at its end
enum class EAnimationLoop : uint8
{
    AsTheSequence, // as the set says
    Loop,
    Once,
};

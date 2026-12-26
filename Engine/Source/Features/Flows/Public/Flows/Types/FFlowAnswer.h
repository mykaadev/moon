#pragma once

#include "Core/CoreMinimal.h"

// Something that a player can answer to a step that waits
struct FFlowAnswer final
{
    /** The pin that the flow leaves by with this answer */
    FString Exit;

    /** What to show, such as the text of a button */
    FString Text;
};

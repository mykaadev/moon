#pragma once

#include "Core/CoreMinimal.h"

// Something that happened in a run of a flow
struct FFlowEvent final
{
    /** The run. It stays where it is until the event is over */
    class MFlowRun* Run = nullptr;

    /** The id of the node, and its step; empty and null when it is about the whole run */
    FString Node;
    const struct FFlowStep* Step = nullptr;

    /** The pin that the flow left by, or the name of the End that it came to; else empty */
    FString Exit;
};

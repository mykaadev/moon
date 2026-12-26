#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/TBehaviorEvent.h"

// What a playing flipbook tells, for behaviors to bind to; never saved
struct FFlipbookEvents final
{
    /** Fires with the event of a frame when that frame starts */
    TBehaviorEvent<const FString&> OnFrameEvent;
};

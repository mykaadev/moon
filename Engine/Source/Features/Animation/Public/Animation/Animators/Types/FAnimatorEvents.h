#pragma once

#include "Core/CoreMinimal.h"
#include "World/Types/TBehaviorEvent.h"

// What an Animator tells, for behaviors to bind to; never saved
struct FAnimatorEvents final
{
    /** Fires with the name of a Name notify, and with the event of a flipbook's frame */
    TBehaviorEvent<const FString&> OnNotify;

    /** Fires with the name of a Name notify whose range ends */
    TBehaviorEvent<const FString&> OnNotifyEnd;

    /** Fires with the name of a sequence that starts */
    TBehaviorEvent<const FString&> OnStarted;

    /** Fires with the name of a sequence each time that it starts again by itself */
    TBehaviorEvent<const FString&> OnLooped;

    /** Fires with the name of a sequence that does not loop when it reaches its end */
    TBehaviorEvent<const FString&> OnCompleted;

    /** Fires with the name of a state that the graph comes to */
    TBehaviorEvent<const FString&> OnStateEntered;

    /** Fires with the name of a state that the graph leaves */
    TBehaviorEvent<const FString&> OnStateLeft;

    /** Fires with the name of a sequence of PlayOver that ended: true at its end, and false when something took its place or no slot shows it any more */
    TBehaviorEvent<const FString&, bool> OnOverEnded;
};

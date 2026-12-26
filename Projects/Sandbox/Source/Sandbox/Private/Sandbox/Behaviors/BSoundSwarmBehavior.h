#pragma once

#include "Audio/Types/AudioTypes.h"
#include "Audio/Types/FSoundCue.h"
#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// Many sounds over the Stress Grid, as a load for the audio; both kinds follow fixed steps
class BSoundSwarmBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnFixedUpdate(float FixedDeltaTime) override;
    void OnDisable() override;
    //~ End BBehavior

private: // Variables
    /** The sound that plays in loops, Loops of them at once */
    MPROPERTY(EditAnywhere)
    FSoundCue LoopSound;

    /** How many loops of LoopSound play at once */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(100000))
    int32 Loops = 0;

    /** The short sound that copies play in turn, each at its copy's place */
    MPROPERTY(EditAnywhere)
    FSoundCue ShotSound;

    /** How many copies each fixed step start ShotSound */
    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(10000))
    int32 Shots = 0;

    /** Counts the short sounds started, to pick the next copy */
    int64 ShotCursor = 0;

    /** The looping sounds playing */
    TArray<FSoundHandle> LoopHandles;
};

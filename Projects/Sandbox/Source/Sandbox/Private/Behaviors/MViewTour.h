#pragma once

#include "CoreMinimal.h"
#include "World/MBehavior.h"

// Hands out console commands in turn, Seconds of game time apart, such as one debug view after
// another, so its scene shows each view and a benchmark measures them all. The Sandbox takes each
// command when its turn comes and runs it; after the last, the tour starts again
class MViewTour final : public MBehavior
{
public: // Functions
    //~ Begin MBehavior
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End MBehavior

    /** The command whose turn came since the last call, taken; none between turns */
    [[nodiscard]] TOptional<FString> TakeCommand();

private: // Variables
    /** The console commands, in the order they run, such as "show lod" */
    MPROPERTY(EditAnywhere)
    TArray<FString> Commands{};

    /** How long each command's turn lasts, in game time */
    MPROPERTY(EditAnywhere, ClampMin(0.1f), Units("s"))
    float Seconds = 1.0f;

    /** The game time since the current turn came */
    float Elapsed = 0.0f;

    /** The index in Commands of the command whose turn comes next */
    int32 Next = 0;

    /** True when a turn came and its command was not taken yet */
    bool bDue = true;
};

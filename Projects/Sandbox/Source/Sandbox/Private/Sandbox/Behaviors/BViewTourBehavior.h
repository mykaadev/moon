#pragma once

#include "Core/CoreMinimal.h"
#include "World/Behaviors/BBehavior.h"

// Hands out console commands in turn, Seconds of game time apart, so a scene shows each view
class BViewTourBehavior final : public BBehavior
{
public: // Functions
    //~ Begin BBehavior
    void OnFixedUpdate(float FixedDeltaTime) override;
    //~ End BBehavior

    /** The command whose turn came since the last call, taken; none between turns */
    [[nodiscard]] TOptional<FString> TakeCommand();

private: // Variables
    /** The console commands, in the order they run, such as "show clusters" */
    MPROPERTY(EditAnywhere)
    TArray<FString> Commands;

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

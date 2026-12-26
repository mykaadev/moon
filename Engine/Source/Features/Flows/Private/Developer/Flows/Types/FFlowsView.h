#pragma once

#include "Core/CoreMinimal.h"

// A step of a flow in the view of all flows
struct FFlowStepView final
{
    /** Its name, with whom it is about */
    FString Title;

    /** What it waits for; empty for nothing to say */
    FString Text;

    /** True while the flow is there; false for one that it left */
    bool bActive = false;

    /** How far it is, from 0 to 1; not set when nobody can say */
    TOptional<float> Progress;
};

// A flow in the view of all flows
struct FFlowRunView final
{
    /** The name of the flow, and that of the entity that it is about */
    FString Title;
    FString About;

    /** What stands at its right: how long it has run and how many of its steps it came to */
    FString Note;

    /** How many flows wait for it */
    int32 Depth = 0;

    /** The last steps that it left, then those where it is */
    TArray<FFlowStepView> Steps;
};

// All flows that run in a game
struct FFlowsView final
{
    /** The flows, each below the one that waits for it */
    TArray<FFlowRunView> Runs;

    /** How many more run than show */
    int32 More = 0;
};

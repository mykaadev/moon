#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"

// A value that a node gave, or keeps for itself while it runs
struct MSTRUCT() FFlowOutput final
{
    MPROPERTY()
    FString Name;

    /** The value as text, such as "2.5" */
    MPROPERTY()
    FString Text;
};

// Where a run is with one node that it came to
struct MSTRUCT() FFlowNodeState final
{
    /** The id of the node */
    MPROPERTY()
    FString Id;

    /** True while the flow is there */
    MPROPERTY()
    bool bActive = false;

    /** How long the flow was there, in seconds */
    MPROPERTY()
    float Time = 0.0f;

    /** How often it came to it */
    MPROPERTY()
    int32 Count = 0;

    /** The pin that it left by last; empty while it never left */
    MPROPERTY()
    FString Exit;

    /** The ids of the links that it came by since it got there */
    MPROPERTY()
    TArray<FString> Arrived;

    MPROPERTY()
    TArray<FFlowOutput> Outputs;
};

// All that a run of a flow is: put it in a save, and SFlowsSubsystem::Restore goes on from there
struct MSTRUCT() FFlowState final
{
    /** The flow, and the name that the run was started with */
    MPROPERTY()
    FAssetId Flow;

    MPROPERTY()
    FString Name;

    /** The name of the End that it came to; empty while it runs */
    MPROPERTY()
    FString Ending;

    /** The nodes that it came to, the one that it left last at the end */
    MPROPERTY()
    TArray<FFlowNodeState> Nodes;

    /** The flow's values by name, as text */
    MPROPERTY()
    TArray<FFlowOutput> Values;

    /** The signals that were sent so far, and how often each was */
    MPROPERTY()
    TArray<FFlowOutput> Signals;
};

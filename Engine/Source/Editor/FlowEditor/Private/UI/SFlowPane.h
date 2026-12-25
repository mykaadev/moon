#pragma once

#include "CoreMinimal.h"

// Draws the panel beside a flow
class SFlowPane final
{
public: // Functions
    /** Draws InData, which the panel's library writes */
    SFlowPane(struct FFlowPaneData& InData, class MEditorContext& InEditor);

    /** Draws the panel, Size pixels big */
    void Draw(FVector2 Size);

private: // Functions
    /** The run that shows with buttons to skip and stop it, and a list to choose another one */
    void DrawBar(class MFlows& Flows, const class MFlowRun& Run);

    /** The steps where it is, what each waits for, and its answers */
    void DrawSteps(MFlows& Flows, const MFlowRun& Run);

    /** What its values are now */
    void DrawValues(const MFlowRun& Run);

    /** A field to send a signal */
    void DrawSignal(MFlows& Flows);

private: // Variables
    /** The state */
    FFlowPaneData& Data;

    /** The editor */
    MEditorContext& Editor;
};

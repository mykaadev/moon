#pragma once

#include "Core/CoreMinimal.h"

// Draws the panel beside a flow
class WFlowPaneWidget final
{
public: // Functions
    /** Draws InData, which the panel's library writes */
    WFlowPaneWidget(struct FFlowPaneData& InData, class IEditorContext& InEditor);

    /** Draws the panel, Size pixels big */
    void Draw(FVector2 Size);

private: // Functions
    /** The run that shows with buttons to skip and stop it, and a list to choose another one */
    void DrawBar(class SFlowsSubsystem& Flows, const class MFlowRun& Run);

    /** The steps where it is, what each waits for, and its answers */
    void DrawSteps(SFlowsSubsystem& Flows, const MFlowRun& Run);

    /** What its values are now */
    void DrawValues(const MFlowRun& Run);

    /** A field to send a signal */
    void DrawSignal(SFlowsSubsystem& Flows);

private: // Variables
    /** The state */
    FFlowPaneData& Data;

    /** The editor */
    IEditorContext& Editor;
};

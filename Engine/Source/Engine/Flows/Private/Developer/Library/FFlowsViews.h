#pragma once

#include "Developer/Data/FFlowsView.h"

// Makes the view of all flows that run
class FFlowsViews final
{
public: // Functions
    FFlowsViews() = delete;

    /** What shows of Flows */
    [[nodiscard]] static FFlowsView Make(const class MFlows& Flows);

    /** The most flows that show, so that the game stays in sight */
    static constexpr int32 MostRuns = 12;

private: // Functions
    /** Adds the runs that the run Parent waits for, and theirs below them */
    static void AddRuns(FFlowsView& View, const MFlows& Flows, const TArray<class MFlowRun*>& Runs, int32 Parent, int32 Depth);

    /** What shows of Run */
    [[nodiscard]] static FFlowRunView MakeRun(const MFlows& Flows, const MFlowRun& Run, int32 Depth);
};

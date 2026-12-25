#pragma once

#include "CoreMinimal.h"
#include "Graphs/Data/FGraphPicture.h"

// Finds the runs of a flow in the game that plays, for its window
class FFlowPane final
{
public: // Functions
    FFlowPane() = delete;

    /** Finds the runs of the flow of Data. The run that shows stays, or else the last one shows */
    static void Update(struct FFlowPaneData& Data, class MEditorContext& Editor);

    /** The run that shows, or null */
    [[nodiscard]] static class MFlowRun* FindRun(const FFlowPaneData& Data, MEditorContext& Editor);

    /** Lights the nodes of Picture where the run is, and the links that it came by */
    static void Light(const FFlowPaneData& Data, MEditorContext& Editor, FGraphPicture& Picture);
};

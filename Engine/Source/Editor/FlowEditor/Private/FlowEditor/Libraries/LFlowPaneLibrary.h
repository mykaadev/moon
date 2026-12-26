#pragma once

#include "Authoring/Graphs/Types/FGraphPicture.h"
#include "Core/CoreMinimal.h"

// Finds the runs of a flow in the game that plays, for its window
class LFlowPaneLibrary final
{
public: // Functions
    LFlowPaneLibrary() = delete;

    /** Finds the runs of the flow of Data. The run that shows stays, or else the last one shows */
    static void Update(struct FFlowPaneData& Data, class IEditorContext& Editor);

    /** The run that shows, or null */
    [[nodiscard]] static class MFlowRun* FindRun(const FFlowPaneData& Data, IEditorContext& Editor);

    /** Lights the nodes of Picture where the run is, and the links that it came by */
    static void Light(const FFlowPaneData& Data, IEditorContext& Editor, FGraphPicture& Picture);
};

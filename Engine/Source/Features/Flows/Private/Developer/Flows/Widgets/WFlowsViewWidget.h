#pragma once

#include "Flows/Types/FFlowsView.h"
#include "UI/Widgets/WUICanvasWidget.h"

// The view of all flows, over the game
class WFlowsViewWidget final
{
public: // Functions
    WFlowsViewWidget() = delete;

    /** Draws View at the top left of the game */
    static void Draw(const FFlowsView& View);

private: // Functions
    /** Draws the line with the name of a flow */
    static void DrawRun(const FFlowRunView& Run, float Width);

    /** Draws a step below its flow */
    static void DrawStep(const FFlowStepView& Step, float Left, float Width);
};

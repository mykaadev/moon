#pragma once

#include "Core/CoreMinimal.h"
#include "SplineEditor/SplinePanel/Types/FSplinePanelData.h"

// Draws the panel of MSplineTool
class WSplinePanelWidget final
{
public: // Functions
    /** Draws for MSplineTool, which holds what this refers to */
    WSplinePanelWidget(class IEditorContext& InEditor, FSplinePanelData& InData);

    /** Draws the panel */
    void Draw();

private: // Functions
    /** Draws what the selected point of Entity's spline is */
    void DrawPoint(FEntity Entity);

private: // Variables
    /** The editor */
    class IEditorContext& Editor;

    /** The handles, and the drag going on */
    FSplinePanelData& Data;
};

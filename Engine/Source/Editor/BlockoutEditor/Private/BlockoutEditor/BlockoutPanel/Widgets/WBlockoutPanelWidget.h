#pragma once

#include "BlockoutEditor/BlockoutPanel/Types/FBlockoutPanelData.h"
#include "Core/CoreMinimal.h"

// Draws the panel of MBlockoutTool
class WBlockoutPanelWidget final
{
public: // Functions
    /** Draws for MBlockoutTool, which holds what this refers to */
    WBlockoutPanelWidget(class IEditorContext& InEditor, FBlockoutPanelData& InData, class MBlockoutTool& InTool);

    /** Draws the panel */
    void Draw();

private: // Functions
    /** Draws the forms, what becomes of them, and their values */
    void DrawForms();

    /** Draws what works on the selected mesh and its parts */
    void DrawParts();

    /** What the mouse does now, for people */
    [[nodiscard]] FStringView GetHint() const;

private: // Variables
    /** The editor */
    class IEditorContext& Editor;

    /** What is drawn and selected */
    FBlockoutPanelData& Data;

    /** The tool, which does what the panel asks */
    class MBlockoutTool& Tool;
};

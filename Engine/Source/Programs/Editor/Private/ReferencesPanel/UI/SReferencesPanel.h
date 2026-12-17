#pragma once

#include "CoreMinimal.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "ReferencesPanel/Data/FReferencesData.h"

// The Reference Viewer: an asset in the middle, what uses it on the left, what it uses on the right
class SReferencesPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its panel */
    static constexpr FName ToolId = FEditorPanels::References;

    /** The panel of InEditor */
    explicit SReferencesPanel(class MEditor& InEditor);

private: // Functions
    /** Draws the panel */
    void Draw();

    /** Which asset, how many levels and which sides */
    void DrawBar();

    /** The boxes and their lines; a click moves to that asset */
    void DrawGraph(FVector2 Size);

    /** The line Edge between the middles of two boxes Width wide */
    void DrawEdge(const class SUICanvas& Canvas, const FReferenceEdge& Edge, TArrayView<const FVector2> Centers, float Width) const;

    /** The box Node around Center */
    static void DrawNode(const class SUICanvas& Canvas, const FReferenceNode& Node, FVector2 Center, FVector2 Size, bool bHovered);

    /** The picked asset: its path, what is wrong, and what a delete breaks */
    void DrawDetails(FVector2 Size);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The links and the graph */
    FReferencesData Data;
};

#pragma once

#include "AnimationEditor/AnimationGraphEditor/Types/FBlendSpaceView.h"
#include "Core/CoreMinimal.h"

struct FAnimationGraphPaneData;

// Draws the points of a blend space and where the character is between them. The mouse moves both
class WBlendSpacePadWidget final
{
public: // Functions
    /** Draws the blend space of InData for InEditor */
    WBlendSpacePadWidget(FAnimationGraphPaneData& InData, class IEditorContext& InEditor);

    /** Draws the pad under its title; nothing for a graph without a blend space */
    void Draw();

private: // Functions
    /** Draws the lines behind the points, and what the values are at the edges */
    void DrawBack(const class WUICanvasWidget& Canvas, const FBlendSpaceView& View) const;

    /** Draws the points, each as bright as much of it shows at Now. Gives the one under the mouse, or IndexNone */
    [[nodiscard]] int32 DrawPoints(const WUICanvasWidget& Canvas, const FBlendSpaceView& View, FVector2 Now) const;

    /** Lets the mouse move a point, or the place where the character is */
    void Drag(const WUICanvasWidget& Canvas, const FBlendSpaceView& View, int32 Hovered);

    /** Where the place On of the pad lies on the canvas, in points */
    [[nodiscard]] static FVector2 GetSpot(const WUICanvasWidget& Canvas, FVector2 On);

private: // Variables
    /** What to draw */
    FAnimationGraphPaneData& Data;

    /** The editor */
    IEditorContext& Editor;
};

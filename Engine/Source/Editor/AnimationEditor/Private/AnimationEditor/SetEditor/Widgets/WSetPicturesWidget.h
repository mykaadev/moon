#pragma once

#include "AnimationEditor/SetEditor/Types/FSetEditorData.h"
#include "Core/CoreMinimal.h"

// The pictures of the chosen sequence: a row for each layer and a column for each direction. A flipbook dropped on a cell shows there
class WSetPicturesWidget final
{
public: // Functions
    WSetPicturesWidget() = delete;

    /** How high the pictures want to be, in points */
    [[nodiscard]] static float GetHeight(const FSetEditorData& Data);

    /** Draws the pictures, Size points large */
    static void Draw(FSetEditorData& Data, class IEditorContext& Editor, FVector2 Size);

private: // Functions
    /** Draws the cells of Sequence, and handles the mouse over them */
    static void DrawCells(FSetEditorData& Data, IEditorContext& Editor, const FAnimationSequence& Sequence);

    /** Draws the arrow of each direction above its column */
    static void DrawDirections(const class WUICanvasWidget& Canvas, const FSetEditorData& Data, const FAnimationSequence& Sequence, float Left, float Cell);

    /** Draws the cell of Layer and Direction from Min to Max */
    static void DrawCell(const WUICanvasWidget& Canvas, FSetEditorData& Data, IEditorContext& Editor, const FAnimationSequence& Sequence, FStringView Layer, int32 Direction, FVector2 Min,
        FVector2 Max);
};

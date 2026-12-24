#pragma once

#include "CoreMinimal.h"
#include "SetEditor/Data/FSetEditorData.h"

// The pictures of the chosen sequence: a row for each layer and a column for each direction. A flipbook dropped on a cell shows there
class SSetPictures final
{
public: // Functions
    SSetPictures() = delete;

    /** How high the pictures want to be, in points */
    [[nodiscard]] static float GetHeight(const FSetEditorData& Data);

    /** Draws the pictures, Size points large */
    static void Draw(FSetEditorData& Data, class MEditorContext& Editor, FVector2 Size);

private: // Functions
    /** Draws the cells of Sequence, and handles the mouse over them */
    static void DrawCells(FSetEditorData& Data, MEditorContext& Editor, const FAnimationSequence& Sequence);

    /** Draws the arrow of each direction above its column */
    static void DrawDirections(const class SUICanvas& Canvas, const FSetEditorData& Data, const FAnimationSequence& Sequence, float Left, float Cell);

    /** Draws the cell of Layer and Direction from Min to Max */
    static void DrawCell(const SUICanvas& Canvas, FSetEditorData& Data, MEditorContext& Editor, const FAnimationSequence& Sequence, FStringView Layer, int32 Direction, FVector2 Min,
        FVector2 Max);
};

#pragma once

#include "AnimationEditor/AnimationGraphEditor/Types/FBlendSpaceView.h"
#include "Core/CoreMinimal.h"

struct FAnimationGraphPaneData;

// Finds the blend space that the panel shows, and changes its values and its points
class LBlendSpacePadLibrary final
{
public: // Functions
    LBlendSpacePadLibrary() = delete;

    /** The blend space that is chosen in the graph, or else the first one that runs, or else the first one. Its Node is null when there is none */
    [[nodiscard]] static FBlendSpaceView Find(const FAnimationGraphPaneData& Data);

    /** Where At lies on the pad: X from 0 at the left to 1, and Y from 0 at the top to 1 */
    [[nodiscard]] static FVector2 ToPad(const FBlendSpaceView& View, FVector2 At);

    /** What lies at On of the pad, on a number of few digits */
    [[nodiscard]] static FVector2 FromPad(const FBlendSpaceView& View, FVector2 On);

    /** Where the character is between the points now */
    [[nodiscard]] static FVector2 GetNow(const FAnimationGraphPaneData& Data, const FBlendSpaceView& View);

    /** True when a person can set the values, which a character of the game may take from elsewhere */
    [[nodiscard]] static bool CanSet(const FAnimationGraphPaneData& Data, const FBlendSpaceView& View);

    /** Gives the values that the node follows what At has */
    static void SetNow(FAnimationGraphPaneData& Data, const FBlendSpaceView& View, FVector2 At);

    /** Moves the point at Index of the node to At in the file of the graph */
    static void MovePoint(const FAnimationGraphPaneData& Data, class IEditorContext& Editor, const FBlendSpaceView& View, int32 Index, FVector2 At);

private: // Functions
    /** The value called Name of the graph, by its place among those of the graph; IndexNone for none */
    [[nodiscard]] static int32 FindValue(const FAnimationGraphPaneData& Data, FStringView Name);

    /** Number between two neighbours of Step */
    [[nodiscard]] static float Round(float Number, float Range);
};

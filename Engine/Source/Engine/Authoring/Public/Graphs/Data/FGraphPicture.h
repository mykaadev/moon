#pragma once

#include "CoreMinimal.h"
#include "Graphs/GraphsTypes.h"

// Boxes with lines between them, which any tool can make and the editor can show
struct FGraphPicture final
{
    /** The boxes */
    TArray<FGraphNodeView> Nodes;

    /** The titled boxes behind them */
    TArray<FGraphCommentView> Comments;

    /** The lines between them */
    TArray<FGraphLinkView> Links;

    /** What the left and the right side show, in the top corners; empty for none */
    FString LeftLabel;
    FString RightLabel;
};

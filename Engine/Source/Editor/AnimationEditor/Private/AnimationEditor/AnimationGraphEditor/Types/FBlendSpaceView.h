#pragma once

#include "Animation/AnimationGraphs/Types/PoseNodes.h"
#include "Core/CoreMinimal.h"

// What the pad of a blend space shows of its two values
struct FBlendSpaceView final
{
    /** The node, by its place in the program; IndexNone for none */
    int32 Place = IndexNone;

    /** What it has in the graph; null for none */
    const FBlendSpaceNode* Node = nullptr;

    /** The least and the most of each value among its points */
    FVector2 Low;
    FVector2 High;

    /** True when its points lie on a plane, and false when they lie on one line */
    bool bPlane = false;

    /** True for a direction, whose X is ahead and so points up on the pad */
    bool bAhead = false;
};

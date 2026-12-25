#pragma once

#include "CoreMinimal.h"
#include "Math/FTransform.h"

// What one step of a recipe for a pose does
enum class EPoseStep : uint8
{
    Clip, // the pose of a clip at a time
    Held, // a pose that is known already
    Mix,  // a pose between two others
};

// One step of a recipe for a pose. The steps that it needs lie before it. Graphs write recipes, and jobs work them out later
struct FPoseStep final
{
    /** What it does */
    EPoseStep Kind = EPoseStep::Clip;

    /** For Clip: what plays, where in it, how long it is, how fast it goes on, and whether it starts again */
    TSharedPtr<const struct FSequenceClip> Clip;
    float Time = 0.0f;
    float Length = 0.0f;
    float Speed = 1.0f;
    bool bLoop = true;

    /** For Held: where each node of the mesh is relative to its parent */
    TSharedPtr<const TArray<FTransform>> Held;

    /** For Mix: the places of the two steps, and how much of the second one shows, from 0 to 1 */
    int32 First = IndexNone;
    int32 Second = IndexNone;
    float Share = 0.0f;
};

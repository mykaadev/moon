#pragma once

#include "Animation/AnimationGraphs/Types/FAnimationOutput.h"
#include "Animation/Animators/Types/FSequencePlay.h"
#include "Animation/Poses/Types/FPoseFade.h"
#include "Core/CoreMinimal.h"

// What one node of a graph keeps from step to step on one entity. It is new again when nothing needs the node for a step
struct FAnimationMemory final
{
    /** The sequence that the node plays, while bPlays */
    FSequencePlay Play;

    /** How long a round of it is, in seconds, and how fast it plays */
    float Length = 0.0f;
    float Speed = 1.0f;

    /** True while the node plays a sequence that the set has */
    bool bPlays = false;

    /** The step in which the node ran last; 0 for a new one */
    uint32 LastRun = 0;

    /** The time that it moved on by in that step, and whether it ran only to go on, as something else showed in its place */
    float Seconds = 0.0f;
    bool bUnseen = false;

    /** What the node gave in that step */
    FAnimationOutput Output;

    /** While the node runs: the pose that it gave in the last step, by its place in CAnimationGraphStateComponent::Before */
    int32 OldPose = IndexNone;

    /** While the node runs: how much of that pose there was */
    float OldShare = 1.0f;

    /** What it showed before, while that still shows */
    FPoseFade Fade;

    /** For the node itself. A slot keeps the number of what plays over it. A state machine keeps how long it is in its state, and that state by its place in the program */
    float Time = 0.0f;
    int32 Choice = IndexNone;
    FVector2 Way;

    /** For a state machine: the arrow whose sequence plays before the state */
    int32 Passing = IndexNone;

    /** For a state machine: the arrow that led to its state, or IndexNone when code asked for it */
    int32 Arrow = IndexNone;

    /** For a state machine: the state that code asked for */
    int32 GoTo = IndexNone;
};

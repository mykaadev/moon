#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FTransform.h"

// What one step of a recipe for a pose does
enum class EPoseStep : uint8
{
    Clip,  // the pose of a clip at a time
    Held,  // a pose that is known already
    Mix,   // a pose between two others
    Add,   // a pose with a movement on top
    Reach, // a pose whose arm or leg gets to a place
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

    /** The places of the steps that it needs. Mix goes from First to Second. Add puts on First what Second has other than Third, or than the rest pose without one. Reach bends First */
    int32 First = IndexNone;
    int32 Second = IndexNone;
    int32 Third = IndexNone;

    /** How much of what it does shows, from 0 to 1 */
    float Share = 0.0f;

    /** For Mix: the node from which on down it does so, or IndexNone for all of them. For Reach: the hand or the foot */
    int32 Bone = IndexNone;

    /** For Mix from a bone on: true to keep the way that the bone faces in Second, whatever it hangs from */
    bool bKeepAim = false;

    /** For Reach: the place to get to, in the space of the node To, or of the mesh for IndexNone */
    int32 To = IndexNone;
    FVector Target;

    /** For Reach: the way that the joint goes in the space of the mesh; 0, 0, 0 for where First has it */
    FVector Bend;
};

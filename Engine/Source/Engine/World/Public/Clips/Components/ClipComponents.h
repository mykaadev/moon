#pragma once

#include "CoreMinimal.h"

// Plays a clip of the entity's mesh, such as a walk, moving the bones that the mesh has
struct MSTRUCT(DisplayName("Clip")) FClipComponent final
{
    /** The clip, by its name in the mesh; empty for the first one */
    MPROPERTY(EditAnywhere, Options("MeshClips"), Tooltip("The movement that it plays, one of those that the entity's mesh brings. Empty plays the first one"))
    FString Clip;

    /** How fast it plays: 1 as it was made, 2 twice as fast, below 0 backward */
    MPROPERTY(EditAnywhere, Tooltip("1 as it was made, 2 twice as fast, below 0 backward"))
    float Speed = 1.0f;

    /** True to start again at the end; false to stay there */
    MPROPERTY(EditAnywhere, DisplayName("Loop"))
    bool bLoop = true;

    /** False to hold the pose it is in */
    MPROPERTY(EditAnywhere, DisplayName("Playing"))
    bool bPlaying = true;

    /** Seconds it has played */
    MPROPERTY(EditAnywhere, DisplayName("Start Time"), Tooltip("How many seconds of the clip have played when the game starts. The editor shows the pose at this time"))
    float Time = 0.0f;
};

// The pose that the entity's mesh is drawn in. What moves the bones sets it, and it is never saved
struct FPoseComponent final
{
    /** The pose; its mesh is the one that the entity shows */
    TSharedPtr<const struct FMeshPose> Pose;

    /** When the pose is one of a single clip: the clip among the mesh's, and the time in it. Else -1 */
    int32 Clip = IndexNone;
    float Seconds = 0.0f;
};

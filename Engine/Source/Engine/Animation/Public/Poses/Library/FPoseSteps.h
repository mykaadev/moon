#pragma once

#include "CoreMinimal.h"
#include "Poses/Data/FPoseStep.h"

// Works with recipes for poses
class FPoseSteps final
{
public: // Functions
    FPoseSteps() = delete;

    /** Adds the step at Place of From to To, after the steps that it needs. Gives its place in To */
    static int32 Copy(const TArray<FPoseStep>& From, int32 Place, TArray<FPoseStep>& To);

    /** Moves the clips of Steps on by Seconds, each at its own speed */
    static void Move(TArray<FPoseStep>& Steps, float Seconds);

    /** Adds a step that shows Share of the pose at Second and the rest of the one at First. Gives its place */
    static int32 Mix(TArray<FPoseStep>& Steps, int32 First, int32 Second, float Share);

    /** Works out the pose at Place: where each node of Mesh is relative to its parent. Any thread can call it */
    static void Work(const TArray<FPoseStep>& Steps, int32 Place, const struct FMeshData& Mesh, TArray<FTransform>& Out);

    /** The same as Mesh is drawn in that pose */
    [[nodiscard]] static TSharedPtr<const struct FMeshPose> MakePose(const TArray<FPoseStep>& Steps, int32 Place, const TSharedPtr<const FMeshData>& Mesh);

    /** Puts each of Out Share of the way from where First has it to where Second does */
    static void Blend(TArrayView<const FTransform> First, TArrayView<const FTransform> Second, float Share, TArray<FTransform>& Out);
};

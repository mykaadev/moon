#pragma once

#include "Animation/Poses/Types/FPoseStep.h"
#include "Core/CoreMinimal.h"

// Works with recipes for poses
class LPoseStepsLibrary final
{
public: // Functions
    LPoseStepsLibrary() = delete;

    /** Adds the step at Place of From to To, after the steps that it needs. Gives its place in To */
    static int32 Copy(const TArray<FPoseStep>& From, int32 Place, TArray<FPoseStep>& To);

    /** Moves the clips of Steps on by Seconds, each at its own speed */
    static void Move(TArray<FPoseStep>& Steps, float Seconds);

    /** Adds a step that shows Share of the pose at Second and the rest of the one at First, from the node Bone on down, or everywhere for IndexNone. Gives its place */
    static int32 Mix(TArray<FPoseStep>& Steps, int32 First, int32 Second, float Share, int32 Bone = IndexNone, bool bKeepAim = false);

    /** Adds the pose at Place again, with all its clips at their first moment. Gives its place */
    static int32 AddStart(TArray<FPoseStep>& Steps, int32 Place);

    /** Works out the pose at Place: where each node of Mesh is relative to its parent. Any thread can call it */
    static void Work(const TArray<FPoseStep>& Steps, int32 Place, const struct FMeshData& Mesh, TArray<FTransform>& Out);

    /** The same as Mesh is drawn in that pose */
    [[nodiscard]] static TSharedPtr<const struct FMeshPose> MakePose(const TArray<FPoseStep>& Steps, int32 Place, const TSharedPtr<const FMeshData>& Mesh);

    /** Puts each of Out Share of the way from where First has it to where Second does */
    static void Blend(TArrayView<const FTransform> First, TArrayView<const FTransform> Second, float Share, TArray<FTransform>& Out);

private: // Functions
    /** Works out Step, which mixes First and Second from a bone on down */
    static void MixFrom(const FPoseStep& Step, const FMeshData& Mesh, TArrayView<const FTransform> First, TArrayView<const FTransform> Second, TArray<FTransform>& Out);

    /** Puts on each of Out Share of what Added has other than Without */
    static void Add(TArrayView<const FTransform> Added, TArrayView<const FTransform> Without, float Share, TArray<FTransform>& Out);
};

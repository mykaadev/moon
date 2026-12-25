#include "Poses/Library/FPoseSteps.h"

#include "Clips/MClips.h"
#include "Meshes/Library/FMeshPoses.h"
#include "Poses/Data/FSequenceClip.h"

int32 FPoseSteps::Copy(const TArray<FPoseStep>& From, int32 Place, TArray<FPoseStep>& To)
{
    FPoseStep Step = From[Place];
    if (Step.Kind == EPoseStep::Mix)
    {
        Step.First = Copy(From, Step.First, To);
        Step.Second = Copy(From, Step.Second, To);
    }
    To.Add(MoveTemp(Step));
    return To.Num() - 1;
}

void FPoseSteps::Move(TArray<FPoseStep>& Steps, float Seconds)
{
    for (FPoseStep& Step : Steps)
    {
        if (Step.Kind == EPoseStep::Clip)
        {
            Step.Time = MClips::GetTimeIn(Step.Length, Step.Time + Seconds * Step.Speed, Step.bLoop);
        }
    }
}

int32 FPoseSteps::Mix(TArray<FPoseStep>& Steps, int32 First, int32 Second, float Share)
{
    FPoseStep& Step = Steps.Emplace();
    Step.Kind = EPoseStep::Mix;
    Step.First = First;
    Step.Second = Second;
    Step.Share = Share;
    return Steps.Num() - 1;
}

void FPoseSteps::Work(const TArray<FPoseStep>& Steps, int32 Place, const FMeshData& Mesh, TArray<FTransform>& Out)
{
    const FPoseStep& Step = Steps[Place];
    if (Step.Kind == EPoseStep::Held)
    {
        Out = *Step.Held;
        return;
    }
    if (Step.Kind == EPoseStep::Clip)
    {
        Out = FMeshPoses::GetRestPose(Mesh);
        FMeshPoses::Sample(Step.Clip->Clip, Step.Time, Out);
        return;
    }
    TArray<FTransform> First;
    TArray<FTransform> Second;
    Work(Steps, Step.First, Mesh, First);
    Work(Steps, Step.Second, Mesh, Second);
    Blend(First, Second, Step.Share, Out);
}

TSharedPtr<const FMeshPose> FPoseSteps::MakePose(const TArray<FPoseStep>& Steps, int32 Place, const TSharedPtr<const FMeshData>& Mesh)
{
    TArray<FTransform> Nodes;
    Work(Steps, Place, *Mesh, Nodes);
    return FMeshPoses::MakePose(Mesh, MoveTemp(Nodes));
}

void FPoseSteps::Blend(TArrayView<const FTransform> First, TArrayView<const FTransform> Second, float Share, TArray<FTransform>& Out)
{
    Out.SetNum(FMath::Min(First.Num(), Second.Num()));
    for (int32 Index = 0; Index < Out.Num(); ++Index)
    {
        Out[Index] = FTransform::Blend(First[Index], Second[Index], Share);
    }
}

#include "Poses/Library/FPoseSteps.h"

#include "Clips/MClips.h"
#include "Meshes/Library/FMeshPoses.h"
#include "Poses/Data/FSequenceClip.h"
#include "Poses/Library/FPoseLimbs.h"

int32 FPoseSteps::Copy(const TArray<FPoseStep>& From, int32 Place, TArray<FPoseStep>& To)
{
    FPoseStep Step = From[Place];
    for (int32* const Needed : {&Step.First, &Step.Second, &Step.Third})
    {
        *Needed = *Needed != IndexNone ? Copy(From, *Needed, To) : IndexNone;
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

int32 FPoseSteps::Mix(TArray<FPoseStep>& Steps, int32 First, int32 Second, float Share, int32 Bone, bool bKeepAim)
{
    FPoseStep& Step = Steps.Emplace();
    Step.Kind = EPoseStep::Mix;
    Step.First = First;
    Step.Second = Second;
    Step.Share = Share;
    Step.Bone = Bone;
    Step.bKeepAim = bKeepAim;
    return Steps.Num() - 1;
}

int32 FPoseSteps::AddStart(TArray<FPoseStep>& Steps, int32 Place)
{
    TArray<FPoseStep> Start;
    (void)Copy(Steps, Place, Start);
    for (FPoseStep& Step : Start)
    {
        Step.Time = 0.0f;
    }
    return Copy(Start, Start.Num() - 1, Steps);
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
        FMeshPoses::Sample(*Step.Clip->Clip, Step.Time, Out);
        return;
    }
    if (Step.Kind == EPoseStep::Reach)
    {
        Work(Steps, Step.First, Mesh, Out);
        const FVector Now = FMeshPoses::GetNodePlace(Mesh, Out, Step.Bone).Location;
        const FVector Target = Step.To != IndexNone ? FMeshPoses::GetNodePlace(Mesh, Out, Step.To).TransformPosition(Step.Target) : Step.Target;
        FPoseLimbs::Reach(Mesh, Out, Step.Bone, Now + (Target - Now) * Step.Share, Step.Bend);
        return;
    }
    TArray<FTransform> First;
    TArray<FTransform> Second;
    Work(Steps, Step.First, Mesh, First);
    Work(Steps, Step.Second, Mesh, Second);
    if (Step.Kind == EPoseStep::Add)
    {
        TArray<FTransform> Without;
        if (Step.Third != IndexNone)
        {
            Work(Steps, Step.Third, Mesh, Without);
        }
        else
        {
            Without = FMeshPoses::GetRestPose(Mesh);
        }
        Out = MoveTemp(First);
        Add(Second, Without, Step.Share, Out);
    }
    else if (Step.Bone != IndexNone)
    {
        MixFrom(Step, Mesh, First, Second, Out);
    }
    else
    {
        Blend(First, Second, Step.Share, Out);
    }
}

void FPoseSteps::MixFrom(const FPoseStep& Step, const FMeshData& Mesh, TArrayView<const FTransform> First, TArrayView<const FTransform> Second, TArray<FTransform>& Out)
{
    Out.SetNum(FMath::Min(First.Num(), Second.Num()));
    for (int32 Index = 0; Index < Out.Num(); ++Index)
    {
        int32 Above = Index;
        while (Above != IndexNone && Above != Step.Bone)
        {
            Above = Mesh.Nodes[Above].Parent;
        }
        Out[Index] = Above == Step.Bone ? FTransform::Blend(First[Index], Second[Index], Step.Share) : First[Index];
    }
    const int32 Parent = Mesh.Nodes[Step.Bone].Parent;
    if (Step.bKeepAim && Parent != IndexNone)
    {
        // Between the ways that it faces in both, seen from the mesh and not from what it hangs from
        const FQuat Faces = FMeshPoses::GetNodePlace(Mesh, First, Step.Bone).Rotation;
        const FQuat Wanted = FMeshPoses::GetNodePlace(Mesh, Second, Step.Bone).Rotation;
        const FQuat Holder = FMeshPoses::GetNodePlace(Mesh, First, Parent).Rotation;
        Out[Step.Bone].Rotation = (Holder.Inverse() * FQuat::Slerp(Faces, Wanted, Step.Share)).GetNormalized();
    }
}

void FPoseSteps::Add(TArrayView<const FTransform> Added, TArrayView<const FTransform> Without, float Share, TArray<FTransform>& Out)
{
    const int32 Count = FMath::Min(Out.Num(), FMath::Min(Added.Num(), Without.Num()));
    for (int32 Index = 0; Index < Count; ++Index)
    {
        FTransform& Node = Out[Index];
        const FQuat Turn = Added[Index].Rotation * Without[Index].Rotation.Inverse();
        Node.Location += (Added[Index].Location - Without[Index].Location) * Share;
        Node.Rotation = (FQuat::Slerp(FQuat::Identity(), Turn, Share) * Node.Rotation).GetNormalized();
        Node.Scale += (Added[Index].Scale - Without[Index].Scale) * Share;
    }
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

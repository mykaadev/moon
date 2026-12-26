#include "Animation/Poses/Libraries/LPoseStepsLibrary.h"

#include "Animation/Poses/Libraries/LPoseLimbsLibrary.h"
#include "Animation/Poses/Types/FSequenceClip.h"
#include "Assets/Meshes/Libraries/LMeshPosesLibrary.h"
#include "World/Clips/Subsystems/SClipsSubsystem.h"

int32 LPoseStepsLibrary::Copy(const TArray<FPoseStep>& From, int32 Place, TArray<FPoseStep>& To)
{
    FPoseStep Step = From[Place];
    for (int32* const Needed : {&Step.First, &Step.Second, &Step.Third})
    {
        *Needed = *Needed != IndexNone ? Copy(From, *Needed, To) : IndexNone;
    }
    To.Add(MoveTemp(Step));
    return To.Num() - 1;
}

void LPoseStepsLibrary::Move(TArray<FPoseStep>& Steps, float Seconds)
{
    for (FPoseStep& Step : Steps)
    {
        if (Step.Kind == EPoseStep::Clip)
        {
            Step.Time = SClipsSubsystem::GetTimeIn(Step.Length, Step.Time + Seconds * Step.Speed, Step.bLoop);
        }
    }
}

int32 LPoseStepsLibrary::Mix(TArray<FPoseStep>& Steps, int32 First, int32 Second, float Share, int32 Bone, bool bKeepAim)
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

int32 LPoseStepsLibrary::AddStart(TArray<FPoseStep>& Steps, int32 Place)
{
    TArray<FPoseStep> Start;
    (void)Copy(Steps, Place, Start);
    for (FPoseStep& Step : Start)
    {
        Step.Time = 0.0f;
    }
    return Copy(Start, Start.Num() - 1, Steps);
}

void LPoseStepsLibrary::Work(const TArray<FPoseStep>& Steps, int32 Place, const FMeshData& Mesh, TArray<FTransform>& Out)
{
    const FPoseStep& Step = Steps[Place];
    if (Step.Kind == EPoseStep::Held)
    {
        Out = *Step.Held;
        return;
    }
    if (Step.Kind == EPoseStep::Clip)
    {
        Out = LMeshPosesLibrary::GetRestPose(Mesh);
        LMeshPosesLibrary::Sample(*Step.Clip->Clip, Step.Time, Out);
        return;
    }
    if (Step.Kind == EPoseStep::Reach)
    {
        Work(Steps, Step.First, Mesh, Out);
        const FVector Now = LMeshPosesLibrary::GetNodePlace(Mesh, Out, Step.Bone).Location;
        const FVector Target = Step.To != IndexNone ? LMeshPosesLibrary::GetNodePlace(Mesh, Out, Step.To).TransformPosition(Step.Target) : Step.Target;
        LPoseLimbsLibrary::Reach(Mesh, Out, Step.Bone, Now + (Target - Now) * Step.Share, Step.Bend);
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
            Without = LMeshPosesLibrary::GetRestPose(Mesh);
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

void LPoseStepsLibrary::MixFrom(const FPoseStep& Step, const FMeshData& Mesh, TArrayView<const FTransform> First, TArrayView<const FTransform> Second, TArray<FTransform>& Out)
{
    Out.SetNum(LMathLibrary::Min(First.Num(), Second.Num()));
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
        const FQuat Faces = LMeshPosesLibrary::GetNodePlace(Mesh, First, Step.Bone).Rotation;
        const FQuat Wanted = LMeshPosesLibrary::GetNodePlace(Mesh, Second, Step.Bone).Rotation;
        const FQuat Holder = LMeshPosesLibrary::GetNodePlace(Mesh, First, Parent).Rotation;
        Out[Step.Bone].Rotation = (Holder.Inverse() * FQuat::Slerp(Faces, Wanted, Step.Share)).GetNormalized();
    }
}

void LPoseStepsLibrary::Add(TArrayView<const FTransform> Added, TArrayView<const FTransform> Without, float Share, TArray<FTransform>& Out)
{
    const int32 Count = LMathLibrary::Min(Out.Num(), LMathLibrary::Min(Added.Num(), Without.Num()));
    for (int32 Index = 0; Index < Count; ++Index)
    {
        FTransform& Node = Out[Index];
        const FQuat Turn = Added[Index].Rotation * Without[Index].Rotation.Inverse();
        Node.Location += (Added[Index].Location - Without[Index].Location) * Share;
        Node.Rotation = (FQuat::Slerp(FQuat::Identity(), Turn, Share) * Node.Rotation).GetNormalized();
        Node.Scale += (Added[Index].Scale - Without[Index].Scale) * Share;
    }
}

TSharedPtr<const FMeshPose> LPoseStepsLibrary::MakePose(const TArray<FPoseStep>& Steps, int32 Place, const TSharedPtr<const FMeshData>& Mesh)
{
    TArray<FTransform> Nodes;
    Work(Steps, Place, *Mesh, Nodes);
    return LMeshPosesLibrary::MakePose(Mesh, MoveTemp(Nodes));
}

void LPoseStepsLibrary::Blend(TArrayView<const FTransform> First, TArrayView<const FTransform> Second, float Share, TArray<FTransform>& Out)
{
    Out.SetNum(LMathLibrary::Min(First.Num(), Second.Num()));
    for (int32 Index = 0; Index < Out.Num(); ++Index)
    {
        Out[Index] = FTransform::Blend(First[Index], Second[Index], Share);
    }
}

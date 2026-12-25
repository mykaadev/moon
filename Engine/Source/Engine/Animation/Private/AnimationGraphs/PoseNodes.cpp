#include "AnimationGraphs/PoseNodes.h"

#include "AnimationGraphs/MAnimationRun.h"
#include "Poses/Library/FBlendShares.h"
#include "Poses/Library/FPoseSteps.h"

void FBlendNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Copy;
    Out.Hue = EUIHue::Cyan;
    Out.AddInput("First", PinType);
    Out.AddInput("Second", PinType);
    Out.AddOutput("Animation", PinType);
    Out.Summary = Share.GetText();
}

void FBlendNode::AddValueNames(TArray<FString>& Out) const
{
    Out.Add(Share.Value);
}

void FBlendNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    // One that does not show goes on unseen, so that it is right when it comes back
    const float Now = Share.Step(Run);
    if (Now <= 0.0f || Now >= 1.0f)
    {
        Out = Run.RunInput(Now <= 0.0f ? "First" : "Second");
        Run.LeaveInput(Now <= 0.0f ? "Second" : "First", true);
        return;
    }
    const FAnimationOutput First = Run.RunInput("First");
    const FAnimationOutput Second = Run.RunInput("Second");
    Out = Now < 0.5f ? First : Second;
    Out.Pose = Run.Mix(First.Pose, Second.Pose, Now);
    Out.Share = FMath::Lerp(First.Share, Second.Share, Now);
}

FVector2 FBlendSpaceNode::FindPlace(const TFunction<const FNamedValue*(FStringView)>& Find) const
{
    const FNamedValue* const First = Find(Value);
    if (First != nullptr && First->Kind == EValueKind::Direction)
    {
        return First->Number;
    }
    const FNamedValue* const Second = Find(SecondValue);
    return FVector2(First != nullptr ? First->Number.X : 0.0f, Second != nullptr ? Second->Number.X : 0.0f);
}

void FBlendSpaceNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Grid;
    Out.Hue = EUIHue::Orange;
    Out.AddOutput("Animation", PinType);
    Out.Summary = Value.IsEmpty() ? FString() : FString::Format("By {}{}{}", Value, SecondValue.IsEmpty() ? "" : " and ", SecondValue);
    if (Value.IsEmpty())
    {
        Out.Problems.Add("follows no value yet: pick one, such as Speed");
    }
    if (Points.IsEmpty())
    {
        Out.Problems.Add("has no points yet: add one for each sequence");
    }
    for (int32 Index = 0; Index < Points.Num(); ++Index)
    {
        const FBlendPoint& Point = Points[Index];
        if (Point.Sequence.IsEmpty())
        {
            Out.Problems.Add(FString::Format("has a point without a sequence at {}, {}", Point.At.X, Point.At.Y));
        }
        if (Points.IndexOfByPredicate([&Point](const FBlendPoint& Each) { return Each.At == Point.At; }) != Index)
        {
            Out.Problems.Add(FString::Format("has two points at {}, {}", Point.At.X, Point.At.Y));
        }
    }
}

void FBlendSpaceNode::AddValueNames(TArray<FString>& Out) const
{
    Out.Add(Value);
    Out.Add(SecondValue);
}

void FBlendSpaceNode::AddSequenceNames(TArray<FString>& Out) const
{
    for (const FBlendPoint& Point : Points)
    {
        Out.Add(Point.Sequence);
    }
}

void FBlendSpaceNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    const FVector2 Wanted = FindPlace([&Run](FStringView Name) { return Run.FindValue(Name); });
    FVector2& Place = Run.GetMemory().Way;
    const bool bAtOnce = Run.IsNew() || Smooth <= 0.0f;

    // After Smooth seconds 95 % of the way is behind it
    Place += (Wanted - Place) * (bAtOnce ? 1.0f : 1.0f - FMath::Exp(-3.0f * Run.GetSeconds() / Smooth));
    TArray<FVector2> Places;
    TArray<FString> Names;
    for (const FBlendPoint& Point : Points)
    {
        Places.Add(Point.At);
        Names.Add(Point.Sequence);
    }
    Run.PlayTogether(Names, FBlendShares::Get(Places, Place), Speed, Loop, Out);
}

void FLayerFromBoneNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Title = Bone.IsEmpty() ? Out.Title : FString::Format("Layer From {}", Bone);
    Out.Icon = EUIIcon::Layers;
    Out.Hue = EUIHue::Green;
    Out.AddInput("Animation", PinType);
    Out.AddInput("Layer", PinType).Label = Bone.IsEmpty() ? FString("Layer") : FString::Format("From {} on", Bone);
    Out.AddOutput("Animation", PinType);
    Out.Summary = Share.GetText();
    if (Bone.IsEmpty())
    {
        Out.Problems.Add("has no bone yet: pick the one where the other animation starts");
    }
}

void FLayerFromBoneNode::AddValueNames(TArray<FString>& Out) const
{
    Out.Add(Share.Value);
}

void FLayerFromBoneNode::AddBoneNames(TArray<FString>& Out) const
{
    Out.Add(Bone);
}

void FLayerFromBoneNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    Out = Run.RunInput("Animation");
    const float Now = Share.Step(Run);
    const int32 From = Run.FindBone(Bone);
    if (Now <= 0.0f || From == IndexNone)
    {
        Run.LeaveInput("Layer", true);
        return;
    }
    const FAnimationOutput Given = Run.RunInput("Layer");
    if (Given.Pose == IndexNone || Given.Pose == Out.Pose)
    {
        return;
    }
    Out.Pose = Run.Mix(Out.Pose, Given.Pose, Now * Given.Share, From, bKeepAim);

    // The name of the bone finds what plays there, as that of a layer does for a character made of pictures
    if (Given.Play != Out.Play && Given.Play != IndexNone)
    {
        Out.Layers.RemoveAll([this](const FAnimationLayerOutput& Each) { return Each.Layer == Bone; });
        FAnimationLayerOutput& Layer = Out.Layers.Emplace();
        Layer.Layer = Bone;
        Layer.Play = Given.Play;
    }
}

void FAdditiveNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Plus;
    Out.Hue = EUIHue::Green;
    Out.AddInput("Animation", PinType);
    Out.AddInput("Added", PinType);
    Out.AddOutput("Animation", PinType);
    Out.Summary = Share.GetText();
}

void FAdditiveNode::AddValueNames(TArray<FString>& Out) const
{
    Out.Add(Share.Value);
}

void FAdditiveNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    Out = Run.RunInput("Animation");
    const float Now = Share.Step(Run);
    if (Now <= 0.0f)
    {
        Run.LeaveInput("Added", true);
        return;
    }
    const FAnimationOutput Given = Run.RunInput("Added");
    if (Given.Pose == IndexNone || Out.Pose == IndexNone)
    {
        return;
    }
    TArray<FPoseStep>& Steps = Run.GetSteps();
    FPoseStep Step;
    Step.Kind = EPoseStep::Add;
    Step.First = Out.Pose;
    Step.Second = Given.Pose;
    Step.Third = From == EAdditiveFrom::ItsStart ? FPoseSteps::AddStart(Steps, Given.Pose) : IndexNone;
    Step.Share = Now * Given.Share;
    Out.Pose = Steps.Add(MoveTemp(Step));
}

void FTwoBoneNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Title = Bone.IsEmpty() ? Out.Title : FString::Format("{} IK", Bone);
    Out.Icon = EUIIcon::Move;
    Out.Hue = EUIHue::Pink;
    Out.AddInput("Animation", PinType);
    Out.AddOutput("Animation", PinType);
    const FString& To = Target.IsEmpty() ? TargetBone : Target;
    const FString How = Share.GetText();
    Out.Summary = To.IsEmpty() ? How : FString::Format("To {}{}{}", To, How.IsEmpty() ? "" : ", ", How);
    if (Bone.IsEmpty())
    {
        Out.Problems.Add("has no bone yet: pick a hand or a foot");
    }
    if (To.IsEmpty())
    {
        Out.Problems.Add("goes nowhere yet: pick a target or a target bone");
    }
}

void FTwoBoneNode::AddValueNames(TArray<FString>& Out) const
{
    Out.Add(Share.Value);
    Out.Add(Target);
}

void FTwoBoneNode::AddBoneNames(TArray<FString>& Out) const
{
    Out.Add(Bone);
    if (Target.IsEmpty())
    {
        Out.Add(TargetBone);
    }
}

void FTwoBoneNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    Out = Run.RunInput("Animation");
    FPoseStep Step;
    Step.Kind = EPoseStep::Reach;
    Step.First = Out.Pose;
    Step.Share = Share.Step(Run);
    Step.Bone = Run.FindBone(Bone);
    Step.Bend = BendTo;
    const FNamedValue* const Place = Run.FindValue(Target);
    Step.To = Target.IsEmpty() ? Run.FindBone(TargetBone) : IndexNone;
    Step.Target = Place != nullptr ? Run.ToModel(Place->Place) + Offset : Offset;
    const bool bHasTarget = Place != nullptr || Step.To != IndexNone;
    if (bHasTarget && Step.First != IndexNone && Step.Bone != IndexNone && Step.Share > 0.0f)
    {
        Out.Pose = Run.GetSteps().Add(MoveTemp(Step));
    }
}

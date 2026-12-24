#include "AnimationGraphs/AnimationNodes.h"

#include "AnimationGraphs/MAnimationRun.h"
#include "Conditions/Library/FConditions.h"

void FResultNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::CircleCheck;
    Out.Hue = EUIHue::Green;
    Out.AddInput("Animation", PinType);
}

void FResultNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    Out = Run.RunInput("Animation");
}

void FPlayNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Title = Sequence.IsEmpty() ? Out.Title : FString::Format("Play {}", Sequence);
    Out.Icon = EUIIcon::Film;
    Out.Hue = EUIHue::Orange;
    Out.AddField("Sequence");
    Out.AddOutput("Animation", PinType);
    if (!SpeedValue.IsEmpty() || Speed != 1.0f)
    {
        const FString Times = Speed != 1.0f ? FString::Format("{}\xC3\x97", Speed) : FString();
        Out.Summary = SpeedValue.IsEmpty() ? FString::Format("Speed {}", Times) : FString::Format("Speed {}{}{}", Times, Times.IsEmpty() ? "" : " ", SpeedValue);
    }
    if (Sequence.IsEmpty())
    {
        Out.Problems.Add("plays nothing yet: pick a sequence");
    }
}

void FPlayNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    const FNamedValue* const Times = Run.FindValue(SpeedValue);
    Run.Play(Sequence, Speed * (Times != nullptr ? Times->Number.X : 1.0f), Loop, Start, Out);
}

void FPlayNode::AddValueNames(TArray<FString>& Out) const
{
    Out.Add(SpeedValue);
}

void FSetDirectionNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::RotateCw;
    Out.Hue = EUIHue::Cyan;
    Out.AddInput("Animation", PinType);
    Out.AddField("Direction");
    Out.AddOutput("Animation", PinType);
}

void FSetDirectionNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    Out = Run.RunInput("Animation");

    // Without a way it stays where it was
    FVector2& Way = Run.GetMemory().Way;
    if (const FNamedValue* const Now = Run.FindValue(Direction); Now != nullptr && Now->Number.Length() > 0.0001f)
    {
        Way = Now->Number;
    }
    if (Way != FVector2())
    {
        Out.Facing = Way;
    }
}

void FSetDirectionNode::AddValueNames(TArray<FString>& Out) const
{
    Out.Add(Direction);
}

void FStateMachineNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Title = Name.IsEmpty() ? Out.Title : Name;
    Out.bOpens = true;
    Out.Icon = EUIIcon::RefreshCw;
    Out.Hue = EUIHue::Violet;
    Out.AddOutput("Animation", PinType);
}

void FStateMachineNode::Begin(FGraphStart& Out) const
{
    (void)Out.Add<FEntryNode>(FVector2(0.0f, 0.0f));
}

void FStateMachineNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    Run.RunMachine(Out);
}

void FEntryNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Play;
    Out.Hue = EUIHue::Green;
}

void FAnyStateNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Star;
    Out.Hue = EUIHue::Cyan;
}

void FStateNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Title = Name.IsEmpty() ? Out.Title : Name;
    Out.bOpens = true;
    Out.Icon = EUIIcon::Film;
    Out.Hue = EUIHue::Orange;
    if (Name.IsEmpty())
    {
        Out.Problems.Add("has no name");
    }
}

void FStateNode::Begin(FGraphStart& Out) const
{
    const int32 Play = Out.Add<FPlayNode>(FVector2(0.0f, 0.0f));
    const int32 Result = Out.Add<FResultNode>(FVector2(320.0f, 0.0f));
    Out.Link(Play, "Animation", Result, "Animation");
}

void FConduitNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Title = Name.IsEmpty() ? Out.Title : Name;
    Out.Summary = FConditions::GetText(Rules);
    Out.Icon = EUIIcon::Funnel;
    Out.Hue = EUIHue::Gray;
    if (const FString Problem = FConditions::FindProblem(Rules); !Problem.IsEmpty())
    {
        Out.Problems.Add(Problem);
    }
}

void FConduitNode::AddValueNames(TArray<FString>& Out) const
{
    FConditions::AddValueNames(Rules, Out);
}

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

void FPlayNode::AddSequenceNames(TArray<FString>& Out) const
{
    Out.Add(Sequence);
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
        for (FAnimationLayerOutput& Layer : Out.Layers)
        {
            Layer.Facing.Reset();
        }
    }
}

void FSetDirectionNode::AddValueNames(TArray<FString>& Out) const
{
    Out.Add(Direction);
}

FRandomNode::FRandomNode()
{
    Choices.SetNum(2);
}

void FRandomNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = "Animation.Dice";
    Out.Hue = EUIHue::Gold;
    for (int32 Index = 0; Index < Choices.Num(); ++Index)
    {
        const FRandomChoice& Choice = Choices[Index];
        Out.AddInput(Choice.Id, PinType).Label = Choice.Weight == 1.0f ? FString::Format("Choice {}", Index + 1) : FString::Format("Choice {} ({}\xC3\x97)", Index + 1, Choice.Weight);
    }
    Out.AddOutput("Animation", PinType);
}

void FRandomNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    FAnimationMemory& Memory = Run.GetMemory();
    if (Run.IsNew() || !Choices.IsValidIndex(Memory.Choice) || Run.EndRound(Choices[Memory.Choice].Id))
    {
        Memory.Choice = Choose(Run);
        Run.StartBlend(Blend);
    }
    if (Memory.Choice != IndexNone)
    {
        Out = Run.RunInput(Choices[Memory.Choice].Id);
    }
}

int32 FRandomNode::Choose(MAnimationRun& Run) const
{
    float All = 0.0f;
    for (const FRandomChoice& Choice : Choices)
    {
        All += Run.HasInput(Choice.Id) ? Choice.Weight : 0.0f;
    }
    float Left = All * Run.TakeRandom();
    int32 Last = IndexNone;
    for (int32 Index = 0; Index < Choices.Num(); ++Index)
    {
        const float Weight = Run.HasInput(Choices[Index].Id) ? Choices[Index].Weight : 0.0f;
        if (Weight <= 0.0f)
        {
            continue;
        }
        Last = Index;
        if (Left < Weight)
        {
            break;
        }
        Left -= Weight;
    }
    return Last;
}

FSelectNode::FSelectNode()
{
    Choices.SetNum(1);
}

void FSelectNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Funnel;
    Out.Hue = EUIHue::Cyan;
    for (const FSelectChoice& Choice : Choices)
    {
        Out.AddInput(Choice.Id, PinType).Label = Choice.Rules.IsEmpty() ? FString("No rule yet") : FConditions::GetText(Choice.Rules);
        if (const FString Problem = Choice.Rules.IsEmpty() ? FString("has a choice without a rule, which never shows") : FConditions::FindProblem(Choice.Rules); !Problem.IsEmpty())
        {
            Out.Problems.Add(Problem);
        }
    }
    Out.AddInput("Otherwise", PinType);
    Out.AddOutput("Animation", PinType);
}

void FSelectNode::AddValueNames(TArray<FString>& Out) const
{
    for (const FSelectChoice& Choice : Choices)
    {
        FConditions::AddValueNames(Choice.Rules, Out);
    }
}

void FSelectNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    const int32 Chosen = Choices.IndexOfByPredicate([&Run](const FSelectChoice& Choice) { return !Choice.Rules.IsEmpty() && Run.AreTrue(Choice.Rules); });
    if (const int32 Shown = Chosen != IndexNone ? Chosen : Choices.Num(); Run.GetMemory().Choice != Shown)
    {
        Run.GetMemory().Choice = Shown;
        Run.StartBlend(Blend);
    }
    const auto RunOne = [this, &Run, &Out](FStringView Pin, bool bShows)
    {
        if (bShows)
        {
            Out = Run.RunInput(Pin);
        }
        else if (Others != ESelectOthers::StartAnew)
        {
            Run.LeaveInput(Pin, Others == ESelectOthers::GoOn);
        }
    };
    for (int32 Index = 0; Index < Choices.Num(); ++Index)
    {
        RunOne(Choices[Index].Id, Index == Chosen);
    }
    RunOne("Otherwise", Chosen == IndexNone);
}

void FSlotNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Title = Name.IsEmpty() ? Out.Title : FString::Format("Slot {}", Name);
    Out.Icon = EUIIcon::Square;
    Out.Hue = EUIHue::Pink;
    Out.AddInput("Animation", PinType);
    Out.AddOutput("Animation", PinType);
}

void FSlotNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    // What is linked to it goes on unseen, so the character comes back to where it is by then
    if (Run.RunOver(Out, Blend))
    {
        Run.LeaveInput("Animation", true);
        return;
    }
    Out = Run.RunInput("Animation");
}

FLayersNode::FLayersNode()
{
    Layers.SetNum(1);
}

void FLayersNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Layers;
    Out.Hue = EUIHue::Green;
    Out.AddInput("Animation", PinType).Label = "All Others";
    for (int32 Index = 0; Index < Layers.Num(); ++Index)
    {
        const FString& Layer = Layers[Index].Layer;
        Out.AddInput(Layers[Index].Id, PinType).Label = Layer.IsEmpty() ? FString("No layer yet") : Layer;
        const int32 First = Layers.IndexOfByPredicate([&Layer](const FLayersChoice& Each) { return Each.Layer == Layer; });
        if (Layer.IsEmpty())
        {
            Out.Problems.Add("has a layer without a name: pick one");
        }
        else if (First != Index)
        {
            Out.Problems.Add(FString::Format("has the layer {} twice", Layer));
        }
    }
    Out.AddOutput("Animation", PinType);
}

void FLayersNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    Out = Run.RunInput("Animation");
    for (const FLayersChoice& Choice : Layers)
    {
        // Of what comes in, only this layer counts
        const FAnimationOutput Given = Run.RunInput(Choice.Id);
        const FAnimationLayerOutput* const Own = Given.FindLayer(Choice.Layer);
        FAnimationLayerOutput Layer;
        Layer.Layer = Choice.Layer;
        Layer.Play = Own != nullptr ? Own->Play : Given.Play;
        Layer.Facing = Own != nullptr && Own->Facing.IsSet() ? Own->Facing : Given.Facing;
        if (Layer.Play != IndexNone)
        {
            Out.Layers.RemoveAll([&Choice](const FAnimationLayerOutput& Each) { return Each.Layer == Choice.Layer; });
            Out.Layers.Add(MoveTemp(Layer));
        }
    }
}

void FUseResultNode::Describe(FGraphNodeDesc& Out) const
{
    Out.Title = Of.IsEmpty() ? Out.Title : FString::Format("Use {}", Of);
    Out.Icon = EUIIcon::Link;
    Out.Hue = EUIHue::Violet;
    Out.AddField("Of");
    Out.AddOutput("Animation", PinType);
    if (Of.IsEmpty())
    {
        Out.Problems.Add("uses nothing yet: pick a state machine or a slot");
    }
}

void FUseResultNode::Run(MAnimationRun& Run, FAnimationOutput& Out) const
{
    Out = Run.RunInput(Input);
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

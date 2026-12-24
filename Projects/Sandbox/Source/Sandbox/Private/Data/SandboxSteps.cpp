#include "Data/SandboxSteps.h"

#include "Components/Data/Components.h"
#include "World/MWorld.h"

float FSandboxStepRun::GetInput(FStringView Pin, float Own) const
{
    const FGraphLink* const Link = Links->FindByPredicate([this, Pin](const FGraphLink& Each)
    {
        return Each.To == Node && Each.In == Pin;
    });
    const float* const Number = Link != nullptr ? Numbers.Find(FString::Format("{}.{}", Link->From, Link->Out)) : nullptr;
    return Number != nullptr ? *Number : Own;
}

void FSandboxStepRun::SetOutput(FStringView Pin, float Number)
{
    Numbers.Add(FString::Format("{}.{}", Node, Pin), Number);
}

void FSandboxStartStep::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Play;
    Out.Hue = EUIHue::Green;
    Out.AddExit();
}

void FSandboxDelayStep::Describe(FGraphNodeDesc& Out) const
{
    FSandboxStep::Describe(Out);
    Out.Icon = EUIIcon::History;
    Out.Hue = EUIHue::Blue;
    Out.AddInput("Seconds");
    Out.AddOutput("Waited", "Float");
}

FStringView FSandboxDelayStep::Run(FSandboxStepRun& Run) const
{
    if (Run.Elapsed < Run.GetInput("Seconds", Seconds))
    {
        return "";
    }
    Run.SetOutput("Waited", Run.Elapsed);
    return "Exit";
}

void FSandboxMoveStep::Describe(FGraphNodeDesc& Out) const
{
    FSandboxStep::Describe(Out);
    Out.Icon = EUIIcon::Move;
    Out.Hue = EUIHue::Teal;
    Out.AddInput("Way");
    Out.AddInput("Seconds");
    if (Way == FVector())
    {
        Out.Problems.Add("has no Way, so nothing moves");
    }
}

FStringView FSandboxMoveStep::Run(FSandboxStepRun& Run) const
{
    // The part of the way for this frame, so that all frames together make the whole way
    const float All = Run.GetInput("Seconds", Seconds);
    const float Before = All > 0.0f ? FMath::Min((Run.Elapsed - Run.DeltaTime) / All, 1.0f) : 0.0f;
    const float Now = All > 0.0f ? FMath::Min(Run.Elapsed / All, 1.0f) : 1.0f;
    if (Run.Entity.HasComponent<FTransformComponent>())
    {
        Run.Entity.EditComponent<FTransformComponent>().Local.Location += Way * (Now - FMath::Max(Before, 0.0f));
    }
    return Now < 1.0f ? "" : "Exit";
}

void FSandboxCompareStep::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Funnel;
    Out.Hue = EUIHue::Violet;
    Out.AddExecute();
    Out.AddExit("Yes");
    Out.AddExit("No");
    Out.AddInput("Value");
    Out.AddInput("Least");
}

FStringView FSandboxCompareStep::Run(FSandboxStepRun& Run) const
{
    return Run.GetInput("Value", Value) >= Run.GetInput("Least", Least) ? "Yes" : "No";
}

void FSandboxSteps::Check(TArray<FGraphProblem>& Out) const
{
    int32 Starts = 0;
    for (const FSandboxStepNode& Node : Nodes)
    {
        Starts += Node.Value.Find<FSandboxStartStep>() != nullptr ? 1 : 0;
        if (Starts > 1 && Node.Value.Find<FSandboxStartStep>() != nullptr)
        {
            Out.Add(FGraphProblem(Node.Id, "Only the first Start runs"));
        }
    }
    if (!Nodes.IsEmpty() && Starts == 0)
    {
        Out.Add(FGraphProblem("", "Nothing runs without a Start"));
    }
}

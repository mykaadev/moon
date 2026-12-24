#include "Data/SandboxSteps.h"

#include "Components/Data/Components.h"
#include "Components/Library/FEntityProperties.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogSandboxSteps = FLogCategory("Sandbox");

float FSandboxStepRun::GetInput(FStringView Pin, float Own) const
{
    return FindInput(Pin).Get(Own);
}

TOptional<float> FSandboxStepRun::FindInput(FStringView Pin) const
{
    const FGraphLink* const Link = Links->FindByPredicate([this, Pin](const FGraphLink& Each)
    {
        return Each.To == Node && Each.In == Pin;
    });
    const float* const Number = Link != nullptr ? Numbers.Find(FString::Format("{}.{}", Link->From, Link->Out)) : nullptr;
    return Number != nullptr ? TOptional<float>(*Number) : TOptional<float>();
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
    Out.AddInput("Value", "Float");
    Out.AddField("Is");
    Out.AddInput("With", "Float");
}

FStringView FSandboxCompareStep::Run(FSandboxStepRun& Run) const
{
    const TOptional<float> First = Run.FindInput("Value");
    const TOptional<float> Second = Run.FindInput("With");
    const TResult<FString> Now = First.IsSet() ? TResult<FString>(FString::Format("{}", *First)) : FEntityProperties::ReadText(Run.Entity, Value);
    if (Now.IsError())
    {
        FLog::Warning(LogSandboxSteps, "Compare goes on at No. {}", Now.GetError().Message);
        return "No";
    }
    return FEntityProperties::Compare(*Now, Is, Second.IsSet() ? FString::Format("{}", *Second) : With) ? "Yes" : "No";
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
        const FSandboxCompareStep* const Compare = Node.Value.Find<FSandboxCompareStep>();
        const bool bLinked = Links.ContainsByPredicate([&Node](const FGraphLink& Link)
        {
            return Link.To == Node.Id && Link.In == "Value";
        });
        if (Compare != nullptr && Compare->Value.IsEmpty() && !bLinked)
        {
            Out.Add(FGraphProblem(Node.Id, "has no Value to look at"));
        }
    }
    if (!Nodes.IsEmpty() && Starts == 0)
    {
        Out.Add(FGraphProblem("", "Nothing runs without a Start"));
    }
}

#include "Sandbox/Types/SandboxTalk.h"

#include "Flows/Objects/MFlowRun.h"

void FSandboxSayStep::Describe(FGraphNodeDesc& Out) const
{
    Out.Icon = EUIIcon::Type;
    Out.Hue = EUIHue::Pink;
    Out.AddExecute();
    Out.AddField("Line");
    if (Answers.IsEmpty())
    {
        Out.AddExit();
    }
    for (const FSandboxAnswer& Answer : Answers)
    {
        Out.AddExit(Answer.Id);
        Out.Pins.Last().Label = Answer.Text;
    }
    if (Line.IsEmpty())
    {
        Out.Problems.Add("has no line");
    }
}

void FSandboxSayStep::AddAnswers([[maybe_unused]] MFlowRun& Flow, TArray<FFlowAnswer>& Out) const
{
    for (const FSandboxAnswer& Answer : Answers)
    {
        FFlowAnswer& Added = Out.Emplace();
        Added.Exit = Answer.Id;
        Added.Text = Answer.Text;
    }
    if (Answers.IsEmpty())
    {
        FFlowAnswer& Added = Out.Emplace();
        Added.Exit = "Exit";
        Added.Text = "Go on";
    }
}

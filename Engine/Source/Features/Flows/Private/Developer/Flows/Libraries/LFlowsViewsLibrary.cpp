#include "Flows/Libraries/LFlowsViewsLibrary.h"

#include "Flows/Subsystems/SFlowsSubsystem.h"
#include "Flows/Types/FlowSteps.h"

/** How many of the steps that a flow left show */
static constexpr int32 MostLeft = 2;

FFlowsView LFlowsViewsLibrary::Make(const SFlowsSubsystem& Flows)
{
    FFlowsView View;
    AddRuns(View, Flows, Flows.GetRuns(), 0, 0);
    return View;
}

void LFlowsViewsLibrary::AddRuns(FFlowsView& View, const SFlowsSubsystem& Flows, const TArray<MFlowRun*>& Runs, int32 Parent, int32 Depth)
{
    for (const MFlowRun* const Run : Runs)
    {
        if (Run->GetPlay().Parent != Parent)
        {
            continue;
        }
        if (View.Runs.Num() < MostRuns)
        {
            View.Runs.Add(MakeRun(Flows, *Run, Depth));
        }
        else
        {
            ++View.More;
        }
        AddRuns(View, Flows, Runs, Run->GetId(), Depth + 1);
    }
}

FFlowRunView LFlowsViewsLibrary::MakeRun(const SFlowsSubsystem& Flows, const MFlowRun& Run, int32 Depth)
{
    FFlowRunView View;
    View.Title = Flows.GetName(Run);
    View.About = Run.GetEntity().IsValid() ? FString(Run.GetEntity().GetName()) : FString();
    View.Depth = Depth;

    // Nodes that only give values are no steps on the way
    int32 Steps = 0;
    for (const FFlowNode& Node : Run.GetFlow().Nodes)
    {
        FGraphNodeDesc Desc;
        if (Node.Value.IsSet())
        {
            Node.Value.Get()->Describe(Desc);
        }
        Steps += Desc.Pins.ContainsByPredicate([](const FGraphPin& Pin) { return Pin.bRuns; }) ? 1 : 0;
    }
    int32 Came = 0;
    TArray<FString> Left;
    for (const FFlowNodeState& State : Run.GetNodes())
    {
        if (State.Count == 0)
        {
            continue;
        }
        ++Came;
        if (!State.bActive)
        {
            Left.Add(State.Id);
        }
    }
    View.Note = Run.IsOver() ? FString("over") : FString::Format("{} of {}  {:.1f} s", Came, Steps, Run.GetAge());
    for (int32 Index = LMathLibrary::Max(Left.Num() - MostLeft, 0); Index < Left.Num(); ++Index)
    {
        View.Steps.Emplace().Title = Run.GetTitle(Left[Index]);
    }
    for (const FFlowNodeState& State : Run.GetNodes())
    {
        if (State.bActive)
        {
            FFlowStepView& Step = View.Steps.Emplace();
            Step.Title = Run.GetTitle(State.Id);
            Step.Text = Flows.Explain(Run.GetId(), State.Id);
            Step.bActive = true;
            Step.Progress = Flows.GetProgress(Run.GetId(), State.Id);
        }
    }
    if (View.Steps.IsEmpty() && !Run.IsOver())
    {
        View.Steps.Emplace().Title = "Waits until its channel is free";
    }
    return View;
}

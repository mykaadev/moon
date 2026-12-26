#include "Flows/Types/FFlow.h"

#include "Flows/Libraries/LFlowRunsLibrary.h"
#include "Flows/Types/FlowSteps.h"

FFlow FFlow::MakeNew()
{
    FFlow Flow;
    FFlowNode& Start = Flow.Nodes.Emplace();
    Start.Id = "start";
    (void)Start.Value.Set<FFlowStartStep>();
    return Flow;
}

void FFlow::AddValueNames(TArray<FString>& Out) const
{
    for (const FFlowValue& Value : Values)
    {
        Out.Add(Value.Name);
    }
}

void FFlow::Check(TArray<FGraphProblem>& Out) const
{
    for (int32 Index = 0; Index < Values.Num(); ++Index)
    {
        const FString& Name = Values[Index].Name;
        const int32 First = Values.IndexOfByPredicate([&Name](const FFlowValue& Each) { return Each.Name == Name; });
        if (Name.IsEmpty())
        {
            Out.Add(FGraphProblem(FString(), "A value has no name"));
        }
        else if (First != Index)
        {
            Out.Add(FGraphProblem(FString(), FString::Format("Two values are called {}", Name)));
        }
    }
    bool bStarts = false;
    for (const FFlowNode& Node : Nodes)
    {
        const FFlowStep* const Step = Node.Value.Get();
        if (Step == nullptr)
        {
            continue;
        }
        const bool bStart = Node.Value.Find<FFlowStartStep>() != nullptr;
        if (bStart && bStarts)
        {
            Out.Add(FGraphProblem(Node.Id, "Only the first Start runs"));
        }
        bStarts = bStarts || bStart;
        const bool bReached = Links.ContainsByPredicate([&Node](const FGraphLink& Link) { return Link.To == Node.Id && Link.In == "Execute"; });
        if (!bStart && !bReached && !LFlowRunsLibrary::IsGiver(*Step))
        {
            Out.Add(FGraphProblem(Node.Id, "Nothing leads here"));
        }
        TArray<FString> Names;
        Step->AddValueNames(Names);
        for (const FString& Name : Names)
        {
            if (!Name.IsEmpty() && !Values.ContainsByPredicate([&Name](const FFlowValue& Value) { return Value.Name == Name; }))
            {
                Out.Add(FGraphProblem(Node.Id, FString::Format("The flow has no value called {}", Name)));
            }
        }
    }
    if (!Nodes.IsEmpty() && !bStarts)
    {
        Out.Add(FGraphProblem(FString(), "Nothing runs without a Start"));
    }
}

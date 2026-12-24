#include "AnimationGraphs/Data/FAnimationGraph.h"

#include "AnimationGraphs/AnimationNodes.h"
#include "AnimationGraphs/Library/FAnimationGraphChecks.h"
#include "Conditions/Library/FConditions.h"

FAnimationGraph FAnimationGraph::MakeNew()
{
    FAnimationGraph Graph;
    const auto AddNode = [&Graph]<typename NodeType>(FStringView Id, const NodeType& Value, FVector2 Place, FStringView Inside)
    {
        FAnimationGraphNode& Node = Graph.Nodes.Emplace();
        Node.Id = FString(Id);
        Node.Place = Place;
        Node.Inside = FString(Inside);
        Node.Value = Value;
    };
    FStateMachineNode Machine;
    Machine.Name = "Moves";
    AddNode("Moves", Machine, FVector2(0.0f, 0.0f), "");
    AddNode("Result", FResultNode(), FVector2(360.0f, 0.0f), "");
    AddNode("Entry", FEntryNode(), FVector2(0.0f, 0.0f), "Moves");
    FAnimationArrow& Link = Graph.Links.Emplace();
    Link.Id = "MovesToResult";
    Link.From = "Moves";
    Link.Out = "Animation";
    Link.To = "Result";
    Link.In = "Animation";
    return Graph;
}

void FAnimationArrow::Describe(FGraphLinkDesc& Out) const
{
    Out.Label = FConditions::GetText(Rules);
    if (bAtEnd)
    {
        Out.Label += Out.Label.IsEmpty() ? "at the end" : ", at the end";
    }
    if (!Between.IsEmpty())
    {
        Out.Label += FString::Format("{}plays {}", Out.Label.IsEmpty() ? "" : ", ", Between);
    }
}

void FAnimationGraph::AddValueNames(TArray<FString>& Out) const
{
    for (const FAnimationValue& Value : Values)
    {
        Out.Add(Value.Name);
    }
}

TResult<void> FAnimationGraph::CanLink(const FAnimationNode& From, const FAnimationNode& To)
{
    // Pins say what fits on their own, so this is about arrows
    if (To.GetLevel() == EAnimationLevel::States && dynamic_cast<const FStateNode*>(&To) == nullptr && dynamic_cast<const FConduitNode*>(&To) == nullptr)
    {
        return MakeError("An arrow leads to a state or to a conduit.");
    }
    if (&From == &To && dynamic_cast<const FConduitNode*>(&To) != nullptr)
    {
        return MakeError("A conduit cannot lead to itself.");
    }
    return {};
}

TResult<void> FAnimationGraph::CanAdd(const FAnimationNode& Node, const FAnimationNode* Holder)
{
    const TOptional<EAnimationLevel> Inside = Holder != nullptr ? Holder->GetInside() : TOptional<EAnimationLevel>(EAnimationLevel::Graph);
    if (!Inside.IsSet())
    {
        return MakeError("Nothing can lie in this node.");
    }
    if (*Inside != Node.GetLevel())
    {
        return Node.GetLevel() == EAnimationLevel::States ? MakeError("States, conduits and what leads to them lie in a state machine.")
                                                          : MakeError("Only states, conduits, an Entry and an Any State lie in a state machine. What a state shows lies in the state.");
    }
    return {};
}

void FAnimationGraph::Check(TArray<FGraphProblem>& Out) const
{
    FAnimationGraphChecks::Check(*this, Out);
}

#pragma once

#include "Animation/AnimationGraphs/Types/AnimationNodes.h"
#include "Animation/AnimationGraphs/Types/FAnimationGraph.h"
#include "Conditions/Types/Conditions.h"
#include "Core/CoreMinimal.h"

// Writes graphs in a few words, for tests. The id of a node is its name
class MAnimationGraphMaker final
{
public: // Functions
    /** Adds a node */
    template <typename NodeType>
    NodeType& Add(FStringView Id, FStringView Inside = "")
    {
        FAnimationGraphNode& Node = Graph.Nodes.Emplace();
        Node.Id = FString(Id);
        Node.Inside = FString(Inside);
        return Node.Value.Set<NodeType>();
    }

    /** Joins two nodes at the pins called Animation, or at the pin In of the second */
    void Wire(FStringView From, FStringView To, FStringView In = "Animation")
    {
        FAnimationArrow& Link = Arrow(From, To);
        Link.Out = "Animation";
        Link.In = FString(In);
    }

    /** Adds a node that plays a sequence with its own name */
    void Play(FStringView Name) { Add<FPlayNode>(Name).Sequence = FString(Name); }

    /** Adds a machine with an Entry called Inside + ".Entry"; at the top it is what shows */
    void Machine(FStringView Name, FStringView State = "")
    {
        Add<FStateMachineNode>(Name, State).Name = FString(Name);
        Add<FEntryNode>(FString::Format("{}Entry", Name), Name);
        const FString Result = FString::Format("{}Result", State);
        Add<FResultNode>(Result, State);
        Wire(Name, Result);
    }

    /** Adds a state that plays a sequence with its own name */
    FPlayNode& State(FStringView Name, FStringView Machine)
    {
        Add<FStateNode>(Name, Machine).Name = FString(Name);
        const FString Play = FString::Format("{}Play", Name);
        const FString Result = FString::Format("{}Result", Name);
        Add<FPlayNode>(Play, Name).Sequence = FString(Name);
        Add<FResultNode>(Result, Name);
        Wire(Play, Result);
        return *Graph.Nodes[Graph.Nodes.Num() - 2].Value.Find<FPlayNode>();
    }

    /** Adds an arrow */
    FAnimationArrow& Arrow(FStringView From, FStringView To)
    {
        FAnimationArrow& Link = Graph.Links.Emplace();
        Link.Id = FString::Format("Link{}", Graph.Links.Num());
        Link.From = FString(From);
        Link.To = FString(To);
        return Link;
    }

    /** Adds an arrow that is taken while the value Name compares with With as Is says */
    FAnimationArrow& ArrowIf(FStringView From, FStringView To, FStringView Name, EComparison Is = EComparison::Equal, FStringView With = "true")
    {
        FAnimationArrow& Link = Arrow(From, To);
        AddRule(Link.Rules, Name, Is, With);
        return Link;
    }

    /** Adds an arrow that is taken at the end of the state */
    FAnimationArrow& ArrowAtEnd(FStringView From, FStringView To)
    {
        FAnimationArrow& Link = Arrow(From, To);
        Link.bAtEnd = true;
        return Link;
    }

    /** Adds a condition to Rules */
    static void AddRule(TArray<TAnyOf<FCondition>>& Rules, FStringView Name, EComparison Is = EComparison::Equal, FStringView With = "true")
    {
        FValueCondition& Condition = Rules.Emplace().Set<FValueCondition>();
        Condition.Name = FString(Name);
        Condition.Is = Is;
        Condition.With = FString(With);
    }

    /** Adds a value */
    FAnimationValue& Value(FStringView Name, EValueKind Kind, FStringView Start = "")
    {
        FAnimationValue& Added = Graph.Values.Emplace();
        Added.Name = FString(Name);
        Added.Kind = Kind;
        Added.Start = FString(Start);
        return Added;
    }

public: // Variables
    /** What it wrote */
    FAnimationGraph Graph;
};

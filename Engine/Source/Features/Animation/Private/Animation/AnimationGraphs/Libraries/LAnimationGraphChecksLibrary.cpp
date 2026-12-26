#include "Animation/AnimationGraphs/Libraries/LAnimationGraphChecksLibrary.h"

#include "Animation/AnimationGraphs/Libraries/LAnimationProgramsLibrary.h"
#include "Animation/AnimationGraphs/Types/AnimationNodes.h"
#include "Conditions/Libraries/LConditionsLibrary.h"
#include "Conditions/Types/Conditions.h"

void LAnimationGraphChecksLibrary::Check(const FAnimationGraph& Graph, TArray<FGraphProblem>& Out)
{
    CheckValues(Graph, Out);
    CheckNames(Graph, Out);
    const TSharedPtr<FAnimationProgram> Program = LAnimationProgramsLibrary::Make(Graph, nullptr);
    CheckResult(*Program, IndexNone, Out);
    for (int32 Index = 0; Index < Program->Nodes.Num(); ++Index)
    {
        if (Program->Nodes[Index].bState)
        {
            CheckResult(*Program, Index, Out);
        }
        else if (Program->Nodes[Index].bMachine)
        {
            CheckMachine(*Program, Index, Out);
        }
    }
    CheckArrows(*Program, Out);
    CheckResults(*Program, Out);
}

void LAnimationGraphChecksLibrary::CheckValues(const FAnimationGraph& Graph, TArray<FGraphProblem>& Out)
{
    for (int32 Index = 0; Index < Graph.Values.Num(); ++Index)
    {
        const FAnimationValue& Value = Graph.Values[Index];
        const int32 First = Graph.Values.IndexOfByPredicate([&Value](const FAnimationValue& Each) { return Each.Name == Value.Name; });
        if (Value.Name.IsEmpty())
        {
            Out.Add(FGraphProblem(FString(), "A value has no name"));
        }
        else if (First != Index)
        {
            Out.Add(FGraphProblem(FString(), FString::Format("Two values are called {}", Value.Name)));
        }
    }
}

void LAnimationGraphChecksLibrary::CheckNames(const FAnimationGraph& Graph, TArray<FGraphProblem>& Out)
{
    const auto CheckAll = [&Graph, &Out](const FString& Part, const TArray<FString>& Names)
    {
        for (const FString& Name : Names)
        {
            const bool bKnown = Name.IsEmpty() || Name == "State.Time" || Name == "State.Left" || Name.StartsWith("Notify.")
                || Graph.Values.ContainsByPredicate([&Name](const FAnimationValue& Value) { return Value.Name == Name; });
            if (!bKnown)
            {
                Out.Add(FGraphProblem(Part, FString::Format("The graph has no value called {}", Name)));
            }
        }
    };
    for (const FAnimationGraphNode& Node : Graph.Nodes)
    {
        TArray<FString> Names;
        if (const FAnimationNode* const Value = Node.Value.Get())
        {
            Value->AddValueNames(Names);
        }
        CheckAll(Node.Id, Names);
    }
    for (const FAnimationArrow& Arrow : Graph.Links)
    {
        TArray<FString> Names;
        LConditionsLibrary::AddValueNames(Arrow.Rules, Names);
        CheckAll(Arrow.Id, Names);

        // A new rule compares with true, which a number never is
        for (const TAnyOf<FCondition>& Rule : Arrow.Rules)
        {
            const FValueCondition* const Compares = Rule.Find<FValueCondition>();
            const bool bNumber = Compares != nullptr && Graph.Values.ContainsByPredicate([Compares](const FAnimationValue& Value)
            {
                return Value.Name == Compares->Name && Value.Kind == EValueKind::Number;
            });
            if (bNumber && !Compares->With.ToFloat().IsSet())
            {
                Out.Add(FGraphProblem(Arrow.Id, FString::Format("{} is a number: compare it with one, not with '{}'", Compares->Name, Compares->With)));
            }
        }
    }
}

void LAnimationGraphChecksLibrary::CheckResult(const FAnimationProgram& Program, int32 Holder, TArray<FGraphProblem>& Out)
{
    const FString Id = Holder != IndexNone ? Program.Nodes[Holder].Id : FString();
    const int32 Result = Holder != IndexNone ? Program.Nodes[Holder].Result : Program.Result;
    if (Result == IndexNone)
    {
        Out.Add(FGraphProblem(Id, Holder != IndexNone ? FString::Format("Nothing shows in {}: it has no Result", GetTitle(Program, Holder))
                                                      : FString("The graph has no Result, so it shows nothing")));
        return;
    }
    if (Program.Nodes[Result].Inputs.IsEmpty())
    {
        Out.Add(FGraphProblem(Program.Nodes[Result].Id, "Nothing is linked to the Result"));
    }
    for (int32 Index = Result + 1; Index < Program.Nodes.Num(); ++Index)
    {
        if (Program.Nodes[Index].Holder == Holder && dynamic_cast<const FResultNode*>(Program.Nodes[Index].Value) != nullptr)
        {
            Out.Add(FGraphProblem(Program.Nodes[Index].Id, "There is another Result, and only the first one counts"));
        }
    }
}

void LAnimationGraphChecksLibrary::CheckMachine(const FAnimationProgram& Program, int32 Machine, TArray<FGraphProblem>& Out)
{
    const FAnimationProgramNode& Info = Program.Nodes[Machine];
    if (Info.Entry == IndexNone || Program.Nodes[Info.Entry].Arrows.IsEmpty())
    {
        Out.Add(FGraphProblem(Info.Entry == IndexNone ? Info.Id : Program.Nodes[Info.Entry].Id,
            FString::Format("Nothing says where {} starts: draw an arrow from {} to a state", GetTitle(Program, Machine), Info.Entry == IndexNone ? "an Entry" : "its Entry")));
        return;
    }

    // Everything that arrows lead to from the Entry and from Any State
    TArray<int32> Reached = {Info.Entry};
    TArray<int32> Arrows = Info.Arrows;
    for (int32 Index = 0; Index < Reached.Num(); ++Index)
    {
        Arrows.Append(Program.Nodes[Reached[Index]].Arrows);
        for (const int32 Arrow : Arrows)
        {
            const int32 Target = Program.Arrows[Arrow].To;
            if (!Reached.Contains(Target))
            {
                Reached.Add(Target);
            }
        }
        Arrows.Clear();
    }
    TArray<FString> Names;
    for (int32 Index = Machine + 1; Index < Info.End; ++Index)
    {
        const FAnimationProgramNode& Node = Program.Nodes[Index];
        if (Node.Holder != Machine || (!Node.bState && Node.Conduit == nullptr))
        {
            continue;
        }
        if (!Reached.Contains(Index))
        {
            Out.Add(FGraphProblem(Node.Id, FString::Format("No arrow leads to {} from the Entry", GetTitle(Program, Index))));
        }
        if (Node.bState && !Node.Name.IsEmpty() && Names.Contains(Node.Name))
        {
            Out.Add(FGraphProblem(Node.Id, FString::Format("Two states are called {}", Node.Name)));
        }
        Names.Add(Node.bState ? Node.Name : FString());
    }
}

void LAnimationGraphChecksLibrary::CheckArrows(const FAnimationProgram& Program, TArray<FGraphProblem>& Out)
{
    for (const FAnimationProgramArrow& Arrow : Program.Arrows)
    {
        if (const FString Problem = LConditionsLibrary::FindProblem(Arrow.Value->Rules); !Problem.IsEmpty())
        {
            Out.Add(FGraphProblem(Arrow.Value->Id, FString::Format("An arrow to {} {}", GetTitle(Program, Arrow.To), Problem)));
        }
        const FAnimationProgramNode& From = Program.Nodes[Arrow.From];
        const bool bStates = From.bState || dynamic_cast<const FAnyStateNode*>(From.Value) != nullptr;
        const bool bSaysNothing = Arrow.Value->Rules.IsEmpty() && !Arrow.Value->bAtEnd;
        if (bStates && bSaysNothing && (Program.Nodes[Arrow.To].Conduit == nullptr || LeadsOnFreely(Program, Arrow.To, 0)))
        {
            Out.Add(FGraphProblem(Arrow.Value->Id, FString::Format("The arrow to {} is never taken: give it a rule, or turn on At the End", GetTitle(Program, Arrow.To))));
        }
    }
}

void LAnimationGraphChecksLibrary::CheckResults(const FAnimationProgram& Program, TArray<FGraphProblem>& Out)
{
    for (int32 Index = 0; Index < Program.Nodes.Num(); ++Index)
    {
        const FAnimationProgramNode& Node = Program.Nodes[Index];
        const FUseResultNode* const Use = dynamic_cast<const FUseResultNode*>(Node.Value);
        if (Use == nullptr || Use->Of.IsEmpty())
        {
            continue;
        }
        if (Node.Inputs.IsEmpty())
        {
            Out.Add(FGraphProblem(Node.Id, FString::Format("No state machine or slot on a level above is called {}", Use->Of)));
        }
        else if (Needs(Program, Node.Inputs[0].Node, Index))
        {
            Out.Add(FGraphProblem(Node.Id, FString::Format("{} needs what lies here itself, so it cannot give it a result", Use->Of)));
        }
    }
}

bool LAnimationGraphChecksLibrary::Needs(const FAnimationProgram& Program, int32 Place, int32 Other)
{
    TArray<int32> Needed;
    Needed.Add(Place);
    for (int32 Next = 0; Next < Needed.Num(); ++Next)
    {
        // All that lies in a node counts, as a machine can come to each of its states
        for (int32 Index = Needed[Next]; Index < Program.Nodes[Needed[Next]].End; ++Index)
        {
            if (Index == Other)
            {
                return true;
            }
            for (const FAnimationProgramInput& Input : Program.Nodes[Index].Inputs)
            {
                if (!Needed.Contains(Input.Node))
                {
                    Needed.Add(Input.Node);
                }
            }
        }
    }
    return false;
}

bool LAnimationGraphChecksLibrary::LeadsOnFreely(const FAnimationProgram& Program, int32 Place, int32 Depth)
{
    const FAnimationProgramNode& Conduit = Program.Nodes[Place];
    return Conduit.Conduit->Rules.IsEmpty() && Depth < Program.Nodes.Num() && Conduit.Arrows.ContainsByPredicate([&Program, Depth](int32 Index)
    {
        const FAnimationProgramArrow& Arrow = Program.Arrows[Index];
        return Arrow.Value->Rules.IsEmpty() && !Arrow.Value->bAtEnd && (Program.Nodes[Arrow.To].Conduit == nullptr || LeadsOnFreely(Program, Arrow.To, Depth + 1));
    });
}

FString LAnimationGraphChecksLibrary::GetTitle(const FAnimationProgram& Program, int32 Place)
{
    const FAnimationProgramNode& Node = Program.Nodes[Place];
    const FStringView Type = Node.bState ? "state" : Node.bMachine ? "state machine" : "conduit";
    return Node.Name.IsEmpty() ? FString::Format("the {}", Type) : FString::Format("the {} {}", Type, Node.Name);
}

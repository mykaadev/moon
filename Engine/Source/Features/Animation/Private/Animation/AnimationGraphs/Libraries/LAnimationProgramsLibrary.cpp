#include "Animation/AnimationGraphs/Libraries/LAnimationProgramsLibrary.h"

#include "Animation/AnimationGraphs/Types/AnimationNodes.h"
#include "World/Libraries/LEntityPropertiesLibrary.h"
#include "World/Registries/MComponentRegistry.h"

static constexpr FLogCategory LogAnimation = FLogCategory("Animation");

TSharedPtr<FAnimationProgram> LAnimationProgramsLibrary::Make(const FAnimationGraph& Graph, const MComponentRegistry* Types)
{
    TSharedPtr<FAnimationProgram> Made = MakeShared<FAnimationProgram>();
    FAnimationProgram& Program = *Made;
    Program.Source = Graph;
    TArray<FString> HolderIds;
    for (const FAnimationGraphNode& Node : Graph.Nodes)
    {
        HolderIds.Add(FindHolder(Graph, Node.Inside));
    }
    AddLevel(Program, HolderIds, "", IndexNone);

    TMap<FString, int32> Places;
    for (int32 Index = 0; Index < Program.Nodes.Num(); ++Index)
    {
        Places.Add(Program.Nodes[Index].Id, Index);
    }
    for (const FAnimationArrow& Link : Program.Source.Links)
    {
        const int32* const From = Places.Find(Link.From);
        const int32* const To = Places.Find(Link.To);
        if (From == nullptr || To == nullptr)
        {
            continue;
        }
        FAnimationProgramNode& Start = Program.Nodes[*From];
        if (Start.Value->GetLevel() == EAnimationLevel::Graph)
        {
            FAnimationProgramInput& Input = Program.Nodes[*To].Inputs.Emplace();
            Input.Pin = Link.In;
            Input.Node = *From;
            continue;
        }
        const int32 Arrow = Program.Arrows.Num();
        FAnimationProgramArrow& Added = Program.Arrows.Emplace();
        Added.Value = &Link;
        Added.From = *From;
        Added.To = *To;

        // Those of Any State belong to the machine
        const bool bAny = dynamic_cast<const FAnyStateNode*>(Start.Value) != nullptr;
        (bAny && Start.Holder != IndexNone ? Program.Nodes[Start.Holder] : Start).Arrows.Add(Arrow);
    }
    for (int32 Index = 0; Index < Program.Nodes.Num(); ++Index)
    {
        // What it uses comes to it like through a link
        const FUseResultNode* const Use = dynamic_cast<const FUseResultNode*>(Program.Nodes[Index].Value);
        const TArray<int32> Results = Use != nullptr ? FindResults(Program, Program.Nodes[Index].Holder) : TArray<int32>();
        const int32 Used = Results.IndexOfByPredicate([&Program, Use](int32 Place) { return Program.Nodes[Place].Name == Use->Of; });
        if (Used != IndexNone)
        {
            FAnimationProgramInput& Input = Program.Nodes[Index].Inputs.Emplace();
            Input.Pin = FString(FUseResultNode::Input);
            Input.Node = Results[Used];
        }
    }
    for (FAnimationProgramNode& Node : Program.Nodes)
    {
        Node.Arrows.Sort([&Program](int32 Left, int32 Right)
        {
            const int32 LeftPriority = Program.Arrows[Left].Value->Priority;
            const int32 RightPriority = Program.Arrows[Right].Value->Priority;
            return LeftPriority != RightPriority ? LeftPriority > RightPriority : Left < Right;
        });
    }
    for (const FAnimationValue& Value : Program.Source.Values)
    {
        TOptional<FEntityProperty>& Followed = Program.Followed.Emplace();
        if (Value.From.IsEmpty() || Types == nullptr)
        {
            continue;
        }
        const TResult<FEntityProperty> Property = LEntityPropertiesLibrary::Parse(*Types, Value.From);
        if (Property.IsOk())
        {
            Followed = *Property;
        }
        else
        {
            LLogLibrary::Warning(LogAnimation, "The value '{}' of an animation graph cannot follow '{}': {}", Value.Name, Value.From, Property.GetError().Message);
        }
    }
    return Made;
}

int32 LAnimationProgramsLibrary::FindState(const FAnimationProgram& Program, FStringView Name)
{
    return Program.Nodes.IndexOfByPredicate([Name](const FAnimationProgramNode& Node)
    {
        return Node.bState && Node.Name == Name;
    });
}

int32 LAnimationProgramsLibrary::FindSlot(const FAnimationProgram& Program, FStringView Name)
{
    return Program.Slots.IndexOfByPredicate([Name](const FString& Slot) { return Slot == Name; });
}

TArray<int32> LAnimationProgramsLibrary::FindResults(const FAnimationProgram& Program, int32 Holder)
{
    TArray<int32> Places;
    for (int32 Level = Holder; Level != IndexNone;)
    {
        // Out of the state to its machine, and to the level that this one lies on
        const int32 Machine = Program.Nodes[Level].Holder;
        Level = Machine != IndexNone ? Program.Nodes[Machine].Holder : IndexNone;
        for (int32 Index = 0; Machine != IndexNone && Index < Program.Nodes.Num(); ++Index)
        {
            const FAnimationProgramNode& Node = Program.Nodes[Index];
            if (Node.Holder == Level && Node.Value->GetLevel() == EAnimationLevel::Graph && !Node.Name.IsEmpty())
            {
                Places.Add(Index);
            }
        }
    }
    return Places;
}

FString LAnimationProgramsLibrary::FindHolder(const FAnimationGraph& Graph, FStringView Id)
{
    // A group is only a look: what lies in it lies where the group does
    FString Holder = FString(Id);
    for (int32 Steps = 0; Steps <= Graph.Groups.Num(); ++Steps)
    {
        const FGraphGroup* const Group = Graph.Groups.FindByPredicate([&Holder](const FGraphGroup& Each) { return Each.Id == Holder; });
        if (Group == nullptr)
        {
            break;
        }
        Holder = Group->Inside;
    }
    return Holder;
}

void LAnimationProgramsLibrary::AddLevel(FAnimationProgram& Program, const TArray<FString>& HolderIds, FStringView HolderId, int32 Holder)
{
    for (int32 Index = 0; Index < Program.Source.Nodes.Num(); ++Index)
    {
        const FAnimationGraphNode& Node = Program.Source.Nodes[Index];
        const FAnimationNode* const Value = Node.Value.Get();
        if (Value == nullptr || Node.Id.IsEmpty() || HolderIds[Index] != HolderId)
        {
            continue;
        }
        const int32 Place = Program.Nodes.Num();
        FAnimationProgramNode Added;
        Added.Value = Value;
        Added.Id = Node.Id;
        Added.Holder = Holder;
        Added.Name = FString(Value->GetName());
        Added.bState = dynamic_cast<const FStateNode*>(Value) != nullptr;
        Added.bMachine = dynamic_cast<const FStateMachineNode*>(Value) != nullptr;
        Added.Conduit = dynamic_cast<const FConduitNode*>(Value);
        if (dynamic_cast<const FSlotNode*>(Value) != nullptr)
        {
            Added.Slot = FindSlot(Program, Added.Name);
            Added.Slot = Added.Slot != IndexNone ? Added.Slot : Program.Slots.Add(Added.Name);
        }
        Program.Nodes.Add(MoveTemp(Added));
        if (dynamic_cast<const FResultNode*>(Value) != nullptr)
        {
            int32& Result = Holder == IndexNone ? Program.Result : Program.Nodes[Holder].Result;
            Result = Result == IndexNone ? Place : Result;
        }
        else if (dynamic_cast<const FEntryNode*>(Value) != nullptr && Holder != IndexNone && Program.Nodes[Holder].Entry == IndexNone)
        {
            Program.Nodes[Holder].Entry = Place;
        }
        if (Value->GetInside().IsSet())
        {
            AddLevel(Program, HolderIds, Node.Id, Place);
        }
        Program.Nodes[Place].End = Program.Nodes.Num();
    }
}

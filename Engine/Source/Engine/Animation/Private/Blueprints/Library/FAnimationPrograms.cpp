#include "Blueprints/Library/FAnimationPrograms.h"

#include "Blueprints/AnimationNodes.h"
#include "Components/Library/FEntityProperties.h"
#include "Components/MComponentRegistry.h"

static constexpr FLogCategory LogAnimation = FLogCategory("Animation");

TSharedPtr<FAnimationProgram> FAnimationPrograms::Make(const FAnimationBlueprint& Blueprint, const MComponentRegistry* Types)
{
    TSharedPtr<FAnimationProgram> Made = MakeShared<FAnimationProgram>();
    FAnimationProgram& Program = *Made;
    Program.Source = Blueprint;
    TArray<FString> HolderIds;
    for (const FAnimationBlueprintNode& Node : Blueprint.Nodes)
    {
        HolderIds.Add(FindHolder(Blueprint, Node.Inside));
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
        const TResult<FEntityProperty> Property = FEntityProperties::Parse(*Types, Value.From);
        if (Property.IsOk())
        {
            Followed = *Property;
        }
        else
        {
            FLog::Warning(LogAnimation, "The value '{}' of an animation blueprint cannot follow '{}': {}", Value.Name, Value.From, Property.GetError().Message);
        }
    }
    return Made;
}

int32 FAnimationPrograms::FindState(const FAnimationProgram& Program, FStringView Name)
{
    return Program.Nodes.IndexOfByPredicate([Name](const FAnimationProgramNode& Node)
    {
        return Node.bState && Node.Name == Name;
    });
}

FString FAnimationPrograms::FindHolder(const FAnimationBlueprint& Blueprint, FStringView Id)
{
    // A group is only a look: what lies in it lies where the group does
    FString Holder = FString(Id);
    for (int32 Steps = 0; Steps <= Blueprint.Groups.Num(); ++Steps)
    {
        const FGraphGroup* const Group = Blueprint.Groups.FindByPredicate([&Holder](const FGraphGroup& Each) { return Each.Id == Holder; });
        if (Group == nullptr)
        {
            break;
        }
        Holder = Group->Inside;
    }
    return Holder;
}

void FAnimationPrograms::AddLevel(FAnimationProgram& Program, const TArray<FString>& HolderIds, FStringView HolderId, int32 Holder)
{
    for (int32 Index = 0; Index < Program.Source.Nodes.Num(); ++Index)
    {
        const FAnimationBlueprintNode& Node = Program.Source.Nodes[Index];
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
        if (const FStateNode* const State = dynamic_cast<const FStateNode*>(Value))
        {
            Added.bState = true;
            Added.Name = State->Name;
        }
        else if (const FStateMachineNode* const Machine = dynamic_cast<const FStateMachineNode*>(Value))
        {
            Added.bMachine = true;
            Added.Name = Machine->Name;
        }
        else if (const FConduitNode* const Conduit = dynamic_cast<const FConduitNode*>(Value))
        {
            Added.Conduit = Conduit;
            Added.Name = Conduit->Name;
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

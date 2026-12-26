#include "AnimationGraphs/Library/FAnimationGraphStates.h"

#include "AnimationGraphs/AnimationNodes.h"
#include "AnimationGraphs/Library/FAnimationPrograms.h"
#include "AnimationGraphs/MAnimationGraphs.h"
#include "AnimationSets/AnimationNotifies.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/Data/FNotifyCall.h"
#include "Components/Library/FEntityProperties.h"
#include "Conditions/Library/FConditions.h"
#include "World/FScenePlane.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogAnimation = FLogCategory("Animation");

FAnimationGraphStateComponent* FAnimationGraphStates::FindOrMake(MEntity Entity)
{
    const FAnimatorComponent* const Animator = Entity.FindComponent<FAnimatorComponent>();
    MAnimationGraphs* const Graphs = Animator != nullptr && Animator->Graph.IsValid() ? Entity.GetWorld()->FindSubsystem<MAnimationGraphs>() : nullptr;
    const TSharedPtr<const FAnimationProgram> Program = Graphs != nullptr ? Graphs->Find(Animator->Graph, Entity.GetWorld()->GetComponentTypes()) : nullptr;
    if (!Program.IsValid())
    {
        return nullptr;
    }
    FAnimationGraphStateComponent& State = Entity.FindOrAddComponent<FAnimationGraphStateComponent>();
    if (State.Program != Program)
    {
        // A file that changed while the game runs goes on where it was
        const FAnimatorSave Saved = State.Program.IsValid() ? Save(State) : FAnimatorSave();
        Begin(State, Program);
        Restore(State, Saved);
        State.Seed = Entity.GetId().GetTypeHash();
    }
    return &State;
}

void FAnimationGraphStates::Begin(FAnimationGraphStateComponent& State, TSharedPtr<const FAnimationProgram> Program)
{
    State = FAnimationGraphStateComponent();
    State.Memories.SetNum(Program->Nodes.Num() + Program->Slots.Num());
    State.Overs.SetNum(Program->Slots.Num());
    State.Values.Emplace().Name = "State.Time";
    State.Values.Emplace().Name = "State.Left";
    for (const FAnimationValue& Value : Program->Source.Values)
    {
        FNamedValue& Added = State.Values.Emplace();
        Added.Name = Value.Name;
        Added.Kind = Value.Kind;
        if (!Value.Start.IsEmpty())
        {
            if (const TResult<void> Read = Added.Read(Value.Start); Read.IsError())
            {
                FLog::Warning(LogAnimation, "A value of an animation graph cannot start: {}", Read.GetError().Message);
            }
        }
        State.Holds.Add(Added.Kind == EValueKind::Trigger ? Value.Hold : 0.0f);
    }
    State.Program = Program;
}

void FAnimationGraphStates::ForgetPoses(FAnimationGraphStateComponent& State)
{
    State.Steps.Clear();
    State.Before.Clear();
    State.Shown.Pose = IndexNone;
    for (FAnimationMemory& Memory : State.Memories)
    {
        Memory.Output.Pose = IndexNone;
        Memory.Fade = FPoseFade();
    }
}

void FAnimationGraphStates::BeginStep(FAnimationGraphStateComponent& State, MEntity Entity)
{
    Follow(State, Entity);
    for (const FString& Name : State.Notified)
    {
        FNamedValue& Added = State.Values.Emplace();
        Added.Name = FString::Format("Notify.{}", Name);
        Added.Kind = EValueKind::Flag;
        Added.Number.X = 1.0f;
    }
    State.Notified.SetNum(0);
}

void FAnimationGraphStates::EndStep(FAnimationGraphStateComponent& State, float DeltaTime, const TArray<FNotifyCall>& Calls, int32 FirstCall)
{
    State.Values.SetNum(FAnimationGraphStateComponent::FirstValue + State.Holds.Num());
    for (int32 Index = 0; Index < State.Holds.Num(); ++Index)
    {
        FNamedValue& Value = State.Values[FAnimationGraphStateComponent::FirstValue + Index];
        if (Value.Kind == EValueKind::Trigger && Value.IsOn())
        {
            State.Holds[Index] -= DeltaTime;
            Value.Number.X = State.Holds[Index] > 0.0f ? 1.0f : 0.0f;
        }
    }
    for (int32 Index = FirstCall; Index < Calls.Num(); ++Index)
    {
        const FNotifyCall& Call = Calls[Index];
        const FNameNotify* const Named = dynamic_cast<const FNameNotify*>(Call.Notify);
        if (Call.Moment == ENotifyMoment::Begin && (Call.Notify == nullptr || Named != nullptr))
        {
            State.Notified.Add(Named != nullptr ? Named->Name : Call.Event);
        }
    }
}

void FAnimationGraphStates::Follow(FAnimationGraphStateComponent& State, MEntity Entity)
{
    const TArray<TOptional<FEntityProperty>>& Followed = State.Program->Followed;
    TOptional<FScenePlane> Plane;
    for (int32 Index = 0; Index < Followed.Num(); ++Index)
    {
        if (!Followed[Index].IsSet())
        {
            continue;
        }
        const void* Value = nullptr;
        for (MEntity Holder = Entity; Holder.IsValid() && Value == nullptr; Holder = Holder.GetParent())
        {
            Value = FEntityProperties::FindValue(*Followed[Index], Holder);
        }
        if (Value != nullptr)
        {
            FNamedValue& Out = State.Values[FAnimationGraphStateComponent::FirstValue + Index];
            if (State.Mesh.IsValid() && Out.Kind == EValueKind::Direction && Followed[Index]->GetType() == EPropertyType::Vector)
            {
                // A character with a model turns itself, so a way is as it sees it: X forward and Y to the right
                const FVector Seen = Entity.ComputeWorldTransform().Rotation.Inverse().RotateVector(*static_cast<const FVector*>(Value));
                Out.Number = FVector2(Seen.X, Seen.Y);
                continue;
            }
            Plane = Plane.IsSet() ? Plane : FScenePlane::Of(*Entity.GetWorld());
            ReadProperty(*Followed[Index], Value, *Plane, Out);
        }
    }
}

void FAnimationGraphStates::ReadProperty(const FEntityProperty& Property, const void* Value, const FScenePlane& Plane, FNamedValue& Out)
{
    FVector2 Number;
    switch (Property.GetType())
    {
    case EPropertyType::Vector2:
        Number = *static_cast<const FVector2*>(Value);
        break;
    case EPropertyType::Vector:
    {
        // A direction is what is left of it on the plane, and a number is all of its length
        const FVector& Whole = *static_cast<const FVector*>(Value);
        Out.Place = Whole;
        Number = Out.Kind == EValueKind::Direction ? Plane.ToPlane(Whole) : FVector2(Whole.Length(), 0.0f);
        break;
    }
    case EPropertyType::String:
        Out.Text = *static_cast<const FString*>(Value);
        return;
    case EPropertyType::Enum:
    {
        const FEnumInfo& Enum = *Property.Steps.Last()->Enum;
        const int32 Index = Enum.Find(Enum.GetValue(Value));
        Out.Text = Index != IndexNone ? FString(Enum.Names[Index]) : FString();
        return;
    }
    default:
        Number = FVector2(FEntityProperties::ReadNumber(Property, Value), 0.0f);
        break;
    }
    if (Out.Kind == EValueKind::Direction)
    {
        Out.Number = Number;
    }
    else if (Out.Kind == EValueKind::Number)
    {
        Out.Number.X = Property.GetType() == EPropertyType::Vector2 ? Number.Length() : Number.X;
    }
    else if (Out.Kind == EValueKind::Flag)
    {
        Out.Number.X = Number.Length() != 0.0f ? 1.0f : 0.0f;
    }
}

FNamedValue* FAnimationGraphStates::FindValue(FAnimationGraphStateComponent& State, FStringView Name, int32& OutPlace)
{
    for (OutPlace = FAnimationGraphStateComponent::FirstValue; OutPlace < FAnimationGraphStateComponent::FirstValue + State.Holds.Num(); ++OutPlace)
    {
        if (State.Values[OutPlace].Name == Name)
        {
            return &State.Values[OutPlace];
        }
    }
    return nullptr;
}

void FAnimationGraphStates::Hold(FAnimationGraphStateComponent& State, int32 Place)
{
    const int32 Index = Place - FAnimationGraphStateComponent::FirstValue;
    State.Holds[Index] = State.Values[Place].Kind == EValueKind::Trigger ? State.Program->Source.Values[Index].Hold : 0.0f;
}

TArray<FString> FAnimationGraphStates::GetStates(const FAnimationGraphStateComponent& State)
{
    TArray<FString> Names;
    for (const int32 Place : FindActive(State))
    {
        Names.Add(State.Program->Nodes[Place].Name);
    }
    return Names;
}

FString FAnimationGraphStates::GetStateText(const FAnimationGraphStateComponent& State)
{
    FString Text;
    int32 Last = IndexNone;
    for (const int32 Place : FindActive(State))
    {
        // One in another, or one beside another
        const FAnimationProgramNode& Node = State.Program->Nodes[Place];
        const bool bInLast = Last != IndexNone && State.Program->Nodes[Node.Holder].Holder == Last;
        Text += Last == IndexNone ? FString(Node.Name) : FString::Format("{}{}", bInLast ? " \xE2\x80\xBA " : ", ", Node.Name);
        Last = Place;
    }
    return Text;
}

TArray<int32> FAnimationGraphStates::FindActive(const FAnimationGraphStateComponent& State)
{
    TArray<int32> Active;
    for (int32 Index = 0; Index < State.Program->Nodes.Num(); ++Index)
    {
        const FAnimationProgramNode& Node = State.Program->Nodes[Index];
        const FAnimationMemory& Memory = State.Memories[Index];
        const int32 Now = Memory.GoTo != IndexNone ? Memory.GoTo : Memory.LastRun != 0 ? Memory.Choice : IndexNone;
        if (Node.bMachine && Now != IndexNone && (Node.Holder == IndexNone || Active.Contains(Node.Holder)))
        {
            Active.Add(Now);
        }
    }
    return Active;
}

TArray<FString> FAnimationGraphStates::Explain(const FAnimationGraphStateComponent& State, MEntity Entity)
{
    TArray<FString> Lines;
    for (const FAnimationGraphWay& Way : FindWays(State, Entity))
    {
        Lines.Add(FString::Format("{} {}{}", Way.Name, Way.Waits.IsEmpty() ? "is ready" : "waits for ", Way.Waits));
    }
    return Lines;
}

TArray<FAnimationGraphWay> FAnimationGraphStates::FindWays(const FAnimationGraphStateComponent& State, MEntity Entity)
{
    const FAnimationProgram& Program = *State.Program;
    FConditionRun Run;
    Run.Entity = Entity;
    Run.Values = State.Values;
    TArray<FAnimationGraphWay> Ways;
    for (int32 Index = 0; Index < Program.Nodes.Num(); ++Index)
    {
        const FAnimationMemory& Memory = State.Memories[Index];
        if (!Program.Nodes[Index].bMachine || Memory.LastRun == 0 || Memory.Choice == IndexNone)
        {
            continue;
        }
        TArray<int32> Arrows = Program.Nodes[Memory.Choice].Arrows;
        Arrows.Append(Program.Nodes[Index].Arrows);
        for (const int32 Each : Arrows)
        {
            const FAnimationProgramArrow& Arrow = Program.Arrows[Each];
            const FAnimationProgramNode& Target = Program.Nodes[Arrow.To];

            // From Any State, the state that is active does not start again by itself
            if (Arrow.To == Memory.Choice && Arrow.From != Memory.Choice && !Arrow.Value->bMayRestart)
            {
                continue;
            }
            const bool bSaysNothing = Arrow.Value->Rules.IsEmpty() && !Arrow.Value->bAtEnd && Target.Conduit == nullptr;
            FString Waits = bSaysNothing ? FString("a rule, as it has none") : FConditions::Explain(Arrow.Value->Rules, Run);
            const FString Gate = Target.Conduit != nullptr ? FConditions::Explain(Target.Conduit->Rules, Run) : FString();
            for (const FString& More : {Gate, Arrow.Value->bAtEnd ? FString("the end of the sequence") : FString()})
            {
                Waits += Waits.IsEmpty() || More.IsEmpty() ? More : FString::Format(", {}", More);
            }
            FAnimationGraphWay& Way = Ways.Emplace();
            Way.Name = FString::Format("{} \xE2\x86\x92 {}", Program.Nodes[Memory.Choice].Name, Target.Name.IsEmpty() ? FString("a conduit") : Target.Name);
            Way.Waits = MoveTemp(Waits);
            Way.To = Target.bState ? Arrow.To : IndexNone;
        }
    }
    return Ways;
}

void FAnimationGraphStates::Go(FAnimationGraphStateComponent& State, int32 Place)
{
    // Each machine on the way out goes to the state that leads in
    for (int32 Target = Place; Target != IndexNone; Target = State.Program->Nodes[State.Program->Nodes[Target].Holder].Holder)
    {
        const int32 Machine = State.Program->Nodes[Target].Holder;
        if (Machine == IndexNone)
        {
            break;
        }

        // A machine that is in an outer state already stays in it
        FAnimationMemory& Memory = State.Memories[Machine];
        const bool bThere = Target != Place && Memory.LastRun != 0 && Memory.Choice == Target && Memory.GoTo == IndexNone;
        Memory.GoTo = bThere ? IndexNone : Target;
    }
}

void FAnimationGraphStates::PlayOver(FAnimationGraphStateComponent& State, int32 Slot, FStringView Sequence, const FPlayOver& How)
{
    (void)StopOver(State, Slot);
    FAnimationOver& Over = State.Overs[Slot];
    Over.Sequence = FString(Sequence);
    Over.How = How;
    Over.Number = State.OverCount++;
    Over.bStarts = true;
}

bool FAnimationGraphStates::StopOver(FAnimationGraphStateComponent& State, int32 Slot)
{
    FAnimationOver& Over = State.Overs[Slot];
    if (Over.Sequence.IsEmpty())
    {
        return false;
    }
    if (!Over.bHeld)
    {
        State.Cancelled.Add(Over.Sequence);
    }
    Clear(Over);
    return true;
}

void FAnimationGraphStates::Clear(FAnimationOver& Over)
{
    // It goes as softly as it came
    const TOptional<float> Blend = Over.How.Blend;
    Over = FAnimationOver();
    Over.How.Blend = Blend;
}

FAnimatorSave FAnimationGraphStates::Save(const FAnimationGraphStateComponent& State)
{
    FAnimatorSave Saved;
    const FAnimationProgram& Program = *State.Program;
    for (int32 Index = 0; Index < State.Holds.Num(); ++Index)
    {
        const FNamedValue& Value = State.Values[FAnimationGraphStateComponent::FirstValue + Index];
        FAnimatorSavedValue& Added = Saved.Values.Emplace();
        Added.Name = Value.Name;
        Added.Text = Value.ToText();
        Added.Hold = State.Holds[Index];
    }
    Saved.Draws = State.Draws;
    const int32 Count = Program.Nodes.Num();
    for (int32 Slot = 0; Slot < State.Overs.Num(); ++Slot)
    {
        const FAnimationOver& Over = State.Overs[Slot];
        const FAnimationMemory& Memory = State.Memories[Count + Slot];
        if (Over.Sequence.IsEmpty())
        {
            continue;
        }
        FAnimatorSavedOver& Added = Saved.Overs.Emplace();
        Added.Slot = Program.Slots[Slot];
        Added.Sequence = Over.Sequence;
        Added.Speed = Over.How.Speed;
        Added.Loop = Over.How.Loop;
        Added.bHold = Over.How.bHold;
        Added.bHeld = Over.bHeld;
        Added.Time = Memory.bPlays && !Over.bStarts ? Memory.Play.Time : Over.How.Start;
    }
    const auto GetId = [&Program, Count](int32 Place) { return Place != IndexNone && Place < Count ? Program.Nodes[Place].Id : FString(); };
    for (int32 Index = 0; Index < Count; ++Index)
    {
        const FAnimationMemory& Memory = State.Memories[Index];
        if (Memory.LastRun == 0 && Memory.GoTo == IndexNone)
        {
            continue;
        }
        const FAnimationProgramNode& Node = Program.Nodes[Index];
        FAnimatorSavedNode& Added = Saved.Nodes.Emplace();
        Added.Id = Node.Id;
        Added.Shows = GetId(Memory.Output.Play);
        Added.ShowsSlot = Memory.Output.Play >= Count ? Memory.Output.Play - Count : IndexNone;
        Added.Time = Memory.Time;
        Added.Way = Memory.Way;
        if (Memory.bPlays)
        {
            Added.Sequence = Memory.Play.Sequence;
            Added.PlayTime = Memory.Play.Time;
            Added.Length = Memory.Length;
            Added.Speed = Memory.Speed;
            Added.Rounds = Memory.Play.Rounds;
            Added.bDone = Memory.Play.bDone;
        }
        if (Node.bMachine)
        {
            Added.State = GetId(Memory.GoTo != IndexNone ? Memory.GoTo : Memory.Choice);
            Added.Passing = Memory.Passing != IndexNone ? Program.Arrows[Memory.Passing].Value->Id : FString();
        }
        else
        {
            Added.Choice = Memory.Choice;
        }
    }
    return Saved;
}

void FAnimationGraphStates::Restore(FAnimationGraphStateComponent& State, const FAnimatorSave& Saved)
{
    const FAnimationProgram& Program = *State.Program;
    for (const FAnimatorSavedValue& Value : Saved.Values)
    {
        int32 Place = IndexNone;
        if (FNamedValue* const Now = FindValue(State, Value.Name, Place); Now != nullptr && Now->Read(Value.Text).IsOk())
        {
            State.Holds[Place - FAnimationGraphStateComponent::FirstValue] = Value.Hold;
        }
    }
    const auto FindPlace = [&Program](const FString& Id)
    {
        return Id.IsEmpty() ? IndexNone : Program.Nodes.IndexOfByPredicate([&Id](const FAnimationProgramNode& Node) { return Node.Id == Id; });
    };
    State.Memories.Clear();
    State.Memories.SetNum(Program.Nodes.Num() + Program.Slots.Num());
    State.Overs.Clear();
    State.Overs.SetNum(Program.Slots.Num());
    State.Draws = Saved.Draws;
    State.Step = 1;
    for (const FAnimatorSavedOver& Over : Saved.Overs)
    {
        if (const int32 Slot = FAnimationPrograms::FindSlot(Program, Over.Slot); Slot != IndexNone)
        {
            FPlayOver How;
            How.Slot = Over.Slot;
            How.Speed = Over.Speed;
            How.Loop = Over.Loop;
            How.Start = Over.Time;
            How.bHold = Over.bHold;
            PlayOver(State, Slot, Over.Sequence, How);
            State.Overs[Slot].bHeld = Over.bHeld;
        }
    }
    for (const FAnimatorSavedNode& Node : Saved.Nodes)
    {
        const int32 Place = FindPlace(Node.Id);
        if (Place == IndexNone)
        {
            continue;
        }
        FAnimationMemory& Memory = State.Memories[Place];
        Memory.LastRun = State.Step;
        Memory.Output.Play = State.Overs.IsValidIndex(Node.ShowsSlot) ? Program.Nodes.Num() + Node.ShowsSlot : FindPlace(Node.Shows);
        Memory.Time = Node.Time;
        Memory.Choice = Node.Choice;
        Memory.Way = Node.Way;
        Memory.bPlays = !Node.Sequence.IsEmpty();
        Memory.Play.Sequence = Node.Sequence;
        Memory.Play.Time = Node.PlayTime;
        Memory.Play.Rounds = Node.Rounds;
        Memory.Play.bDone = Node.bDone;
        Memory.Length = Node.Length;
        Memory.Speed = Node.Speed;
        if (Program.Nodes[Place].bMachine)
        {
            const int32 Now = FindPlace(Node.State);
            const bool bFits = Now != IndexNone && Program.Nodes[Now].bState && Program.Nodes[Now].Holder == Place;
            Memory.Choice = bFits ? Now : IndexNone;
            Memory.Passing = bFits ? Program.Arrows.IndexOfByPredicate([&Node](const FAnimationProgramArrow& Arrow) { return Arrow.Value->Id == Node.Passing; }) : IndexNone;
            Memory.bPlays = Memory.bPlays && Memory.Passing != IndexNone;
        }
    }
}

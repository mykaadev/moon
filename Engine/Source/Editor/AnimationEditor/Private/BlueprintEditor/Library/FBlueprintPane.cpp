#include "BlueprintEditor/Library/FBlueprintPane.h"

#include "AnimationSets/Library/FAnimationSets.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/Data/FNotifyCall.h"
#include "Application/MApplication.h"
#include "Blueprints/Library/FAnimationPrograms.h"
#include "Blueprints/Library/FBlueprintStates.h"
#include "Blueprints/MAnimationRun.h"
#include "EditorContext/MEditorContext.h"
#include "Graphs/Library/FGraphLevels.h"
#include "Graphs/MGraph.h"
#include "Properties/PropertiesTypes.h"
#include "World/MWorld.h"

// The length of a step of the preview, and the most time that a frame takes from the clock, in seconds
static constexpr float StepSeconds = 1.0f / 60.0f;
static constexpr float MostSeconds = 0.1f;

// How long the arrow that led to a state stays lit, in seconds
static constexpr float ArrowSeconds = 0.7f;

void FBlueprintPane::Read(FBlueprintPaneData& Data, const FAnimationBlueprint& Blueprint)
{
    // Its values follow nothing, as there is no entity: a person sets them
    const TSharedPtr<const FAnimationProgram> Program = FAnimationPrograms::Make(Blueprint, nullptr);
    const FAnimatorSave Saved = Data.Preview.Program.IsValid() ? FBlueprintStates::Save(Data.Preview) : FAnimatorSave();
    FBlueprintStates::Begin(Data.Preview, Program);
    FBlueprintStates::Restore(Data.Preview, Saved);
    Data.bMeasured = false;
}

void FBlueprintPane::Restart(FBlueprintPaneData& Data)
{
    FBlueprintStates::Begin(Data.Preview, TSharedPtr<const FAnimationProgram>(Data.Preview.Program));
    Data.bPlaying = true;
}

void FBlueprintPane::Update(FBlueprintPaneData& Data, MEditorContext& Editor)
{
    // The selected character, or else the first one with this blueprint
    Data.Live = MEntity();
    if (Editor.IsPlaying())
    {
        const MEntity Selected = Editor.GetSelection();
        Editor.GetShownWorld().Each<FAnimatorComponent>([&Data, Selected](MEntity Entity, const FAnimatorComponent& Animator)
        {
            const bool bFits = Animator.Blueprint == Data.Asset && Entity.HasComponent<FBlueprintStateComponent>();
            if (bFits && (!Data.Live.IsValid() || Entity == Selected))
            {
                Data.Live = Entity;
            }
        });
    }
    MAnimationSets& Sets = Editor.GetApplication().GetSubsystem<MAnimationSets>();
    const FAnimationSet* const Set = FindSet(Data, Editor);
    if (Set != nullptr && (!Data.bMeasured || Data.MeasuredAt != Sets.GetForgetCount()))
    {
        Data.Room = FCharacterRoom();
        for (const FAnimationSequence& Sequence : Set->Sequences)
        {
            SCharacter::Measure(Editor, *Set, Sequence, Data.Room);
        }
        Data.bMeasured = true;
        Data.MeasuredAt = Sets.GetForgetCount();
    }

    const double Clock = Editor.GetApplication().GetRunSeconds();
    Data.Rest += FMath::Min(static_cast<float>(Clock - Data.ClockBefore), MostSeconds);
    Data.ClockBefore = Clock;
    const bool bMoves = Set != nullptr && Data.bPlaying && !Data.Live.IsValid() && Data.Preview.Program.IsValid();
    for (; bMoves && Data.Rest >= StepSeconds; Data.Rest -= StepSeconds)
    {
        Step(Data, *Set, Sets, StepSeconds);
    }
    Data.Rest = bMoves ? Data.Rest : 0.0f;
}

void FBlueprintPane::Step(FBlueprintPaneData& Data, const FAnimationSet& Set, MAnimationSets& Sets, float Seconds)
{
    // What notifies do needs a scene, so they only say here that they happened
    TArray<FNotifyCall> Calls;
    TArray<FAnimatorTold> Told;
    FBlueprintStateComponent& State = Data.Preview;
    FBlueprintStates::BeginStep(State, MEntity());
    MAnimationRun(State, Set, Sets, FAnimationNotifyRun(), Data.Direction, Calls, Told).Step(Seconds);
    FBlueprintStates::EndStep(State, Seconds, Calls, 0);
    const FAnimationMemory* const Shown = State.Shown.Play != IndexNone ? &State.Memories[State.Shown.Play] : nullptr;
    const FAnimationSequence* const Sequence = Shown != nullptr ? FAnimationSets::FindSequence(Set, Shown->Play.Sequence) : nullptr;
    if (Sequence != nullptr)
    {
        Data.Direction = FAnimationSets::FindDirection(*Sequence, State.Shown.Facing.IsSet() ? *State.Shown.Facing : FVector2(1.0f, 0.0f), Data.Direction);
    }
}

const FBlueprintStateComponent* FBlueprintPane::FindState(const FBlueprintPaneData& Data)
{
    const FBlueprintStateComponent* const Live = Data.Live.IsValid() ? Data.Live.FindComponent<FBlueprintStateComponent>() : nullptr;
    const FBlueprintStateComponent* const Shown = Live != nullptr ? Live : &Data.Preview;
    return Shown->Program.IsValid() ? Shown : nullptr;
}

FBlueprintStateComponent* FBlueprintPane::EditState(FBlueprintPaneData& Data)
{
    FBlueprintStateComponent* const Live = Data.Live.IsValid() ? Data.Live.FindComponentToEdit<FBlueprintStateComponent>() : nullptr;
    FBlueprintStateComponent* const Shown = Live != nullptr ? Live : &Data.Preview;
    return Shown->Program.IsValid() ? Shown : nullptr;
}

const FAnimationSet* FBlueprintPane::FindSet(const FBlueprintPaneData& Data, MEditorContext& Editor)
{
    const FAnimatorComponent* const Animator = Data.Live.IsValid() ? Data.Live.FindComponent<FAnimatorComponent>() : nullptr;
    const FBlueprintStateComponent* const State = FindState(Data);
    const FAssetId Own = State != nullptr ? State->Program->Source.Set : FAssetId();
    return Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(Animator != nullptr && Animator->Set.IsValid() ? Animator->Set : Own);
}

void FBlueprintPane::SetValue(FBlueprintPaneData& Data, int32 Place, const FNamedValue& Value)
{
    FBlueprintStateComponent* const State = EditState(Data);
    const int32 At = FBlueprintStateComponent::FirstValue + Place;
    if (State != nullptr && State->Values.IsValidIndex(At))
    {
        State->Values[At].Number = Value.Number;
        State->Values[At].Text = Value.Text;
        FBlueprintStates::Hold(*State, At);
    }
}

void FBlueprintPane::Go(FBlueprintPaneData& Data, int32 Place)
{
    if (FBlueprintStateComponent* const State = EditState(Data); State != nullptr && State->Program->Nodes.IsValidIndex(Place))
    {
        FBlueprintStates::Go(*State, Place);
    }
}

void FBlueprintPane::Light(const FBlueprintPaneData& Data, FGraphPicture& Picture)
{
    const FBlueprintStateComponent* const State = FindState(Data);
    if (State == nullptr || State->Step == 0)
    {
        return;
    }
    const FAnimationProgram& Program = *State->Program;
    const auto GetShare = [State](int32 Play) -> TOptional<float>
    {
        const FAnimationMemory* const Memory = Play != IndexNone ? &State->Memories[Play] : nullptr;
        return Memory != nullptr && Memory->bPlays && Memory->Length > 0.0f ? TOptional<float>(Memory->Play.Time / Memory->Length) : TOptional<float>();
    };
    for (int32 Index = 0; Index < Program.Nodes.Num(); ++Index)
    {
        const FAnimationProgramNode& Node = Program.Nodes[Index];
        FGraphNodeView* const Box = Picture.Nodes.FindByPredicate([&Node](const FGraphNodeView& Each) { return Each.Id == Node.Id; });
        if (Box == nullptr)
        {
            continue;
        }

        // A state runs while its machine is in it, and any other node when it ran in the last step
        const FAnimationMemory& Memory = State->Memories[Index];
        const FAnimationMemory* const Machine = Node.Holder != IndexNone && Program.Nodes[Node.Holder].bMachine ? &State->Memories[Node.Holder] : nullptr;
        const bool bState = Node.bState && Machine != nullptr;
        Box->bLit = bState ? Machine->LastRun == State->Step && Machine->Choice == Index : Memory.LastRun == State->Step;
        if (Box->bLit)
        {
            Box->Progress = GetShare(bState ? Machine->Output.Play : Memory.Output.Play);
        }
    }
    for (FGraphLinkView& Link : Picture.Links)
    {
        if (!Link.bArrow)
        {
            Link.bLit = Picture.Nodes[Link.From].bLit && Picture.Nodes[Link.To].bLit;
        }
    }
    for (const FAnimationMemory& Memory : State->Memories)
    {
        const FString Took = Memory.LastRun == State->Step && Memory.Arrow != IndexNone && Memory.Time < ArrowSeconds ? Program.Arrows[Memory.Arrow].Value->Id : FString();
        for (FGraphLinkView& Link : Picture.Links)
        {
            Link.bLit |= !Took.IsEmpty() && Link.Id == Took;
        }
    }
}

TResult<FString> FBlueprintPane::MakeParts(const MGraph& Graph, FStringView Sequence, FStringView Level)
{
    // The node that the level lies in says what fits; a group on the way changes nothing
    const FAnimationBlueprint& Blueprint = *static_cast<const FAnimationBlueprint*>(Graph.GetObject());
    EAnimationLevel Kind = EAnimationLevel::Graph;
    for (const FString& Id : FGraphLevels::GetPath(Graph, Level))
    {
        const int32 Index = Graph.FindNode(Id);
        const FAnimationNode* const Node = Index != IndexNone ? Blueprint.Nodes[Index].Value.Get() : nullptr;
        Kind = Node != nullptr ? Node->GetInside().Get(Kind) : Kind;
    }

    // The new parts are made in a graph of their own
    FAnimationBlueprint Parts;
    const MGraph Made = MGraph(Graph.GetKind(), &Parts);
    FString Holder;
    if (Kind == EAnimationLevel::States)
    {
        const TResult<FString> Machine = Made.AddNode("StateMachineNode", FVector2());
        ENGINE_RETURN_IF_ERROR(Machine);
        Holder = *Machine;
    }
    const TResult<FString> Added = Made.AddNode(Kind == EAnimationLevel::States ? "StateNode" : "PlayNode", FVector2(), Holder);
    ENGINE_RETURN_IF_ERROR(Added);
    for (FAnimationBlueprintNode& Node : Parts.Nodes)
    {
        if (FPlayNode* const Play = Node.Value.Find<FPlayNode>())
        {
            Play->Sequence = FString(Sequence);
        }
        if (FStateNode* const State = Node.Value.Find<FStateNode>())
        {
            // No two states have one name
            const auto IsUsed = [&Blueprint](const FString& Name)
            {
                return Blueprint.Nodes.ContainsByPredicate([&Name](const FAnimationBlueprintNode& Each)
                {
                    const FStateNode* const Other = Each.Value.Find<FStateNode>();
                    return Other != nullptr && Other->Name == Name;
                });
            };
            State->Name = FString(Sequence);
            for (int32 Number = 2; IsUsed(State->Name); ++Number)
            {
                State->Name = FString::Format("{} {}", Sequence, Number);
            }
        }
    }
    return Made.Copy({*Added});
}

void FBlueprintPane::Check(MEditorContext& Editor, const MGraph& Graph, TArray<FGraphProblem>& Out)
{
    const FAnimationBlueprint& Blueprint = *static_cast<const FAnimationBlueprint*>(Graph.GetObject());
    if (!Blueprint.Set.IsValid())
    {
        Out.Add(FGraphProblem(FString(), "It has no animation set, so an Animator must have one"));
        return;
    }
    const FAnimationSet* const Set = Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(Blueprint.Set);
    if (Set == nullptr)
    {
        Out.Add(FGraphProblem(FString(), "Its animation set cannot be read"));
        return;
    }
    const auto CheckName = [Set, &Out](const FString& Part, const FString& Sequence)
    {
        if (!Sequence.IsEmpty() && FAnimationSets::FindSequence(*Set, Sequence) == nullptr)
        {
            Out.Add(FGraphProblem(Part, FString::Format("The animation set has no sequence called {}", Sequence)));
        }
    };
    for (const FAnimationBlueprintNode& Node : Blueprint.Nodes)
    {
        if (const FPlayNode* const Play = Node.Value.Find<FPlayNode>())
        {
            CheckName(Node.Id, Play->Sequence);
        }
    }
    for (const FAnimationArrow& Arrow : Blueprint.Links)
    {
        CheckName(Arrow.Id, Arrow.Between);
    }
}

/** The blueprint that the field Row is a part of, or null */
static const FAnimationBlueprint* FindBlueprint(const FPropertyRowView& Row)
{
    const bool bBlueprint = Row.Whole != nullptr && Row.WholeStruct == &FReflection::GetStruct<FAnimationBlueprint>();
    return bBlueprint ? static_cast<const FAnimationBlueprint*>(Row.Whole) : nullptr;
}

TOptional<TArray<FString>> FBlueprintPane::GetSequences(MEditorContext& Editor, const FPropertyRowView& Row)
{
    const FAnimationBlueprint* const Blueprint = FindBlueprint(Row);
    const FAnimationSet* const Set = Blueprint != nullptr ? Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(Blueprint->Set) : nullptr;
    if (Set == nullptr)
    {
        return {};
    }
    TArray<FString> Names;
    for (const FAnimationSequence& Sequence : Set->Sequences)
    {
        Names.Add(Sequence.Name);
    }
    return Names;
}

TOptional<TArray<FString>> FBlueprintPane::GetValues(const FPropertyRowView& Row, EValueKind Kind)
{
    const FAnimationBlueprint* const Blueprint = FindBlueprint(Row);
    if (Blueprint == nullptr)
    {
        return {};
    }
    TArray<FString> Names;
    for (const FAnimationValue& Value : Blueprint->Values)
    {
        if (Value.Kind == Kind)
        {
            Names.Add(Value.Name);
        }
    }
    return Names;
}

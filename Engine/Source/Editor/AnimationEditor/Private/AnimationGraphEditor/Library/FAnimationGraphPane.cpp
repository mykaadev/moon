#include "AnimationGraphEditor/Library/FAnimationGraphPane.h"

#include "AnimationGraphs/Library/FAnimationGraphStates.h"
#include "AnimationGraphs/Library/FAnimationPrograms.h"
#include "AnimationGraphs/MAnimationRun.h"
#include "AnimationSets/Library/FAnimationSets.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/Data/FNotifyCall.h"
#include "Animators/Library/FAnimatorPlays.h"
#include "Application/MApplication.h"
#include "Clips/Components/ClipComponents.h"
#include "Components/Data/Components.h"
#include "EditorContext/MEditorContext.h"
#include "Graphs/Library/FGraphLevels.h"
#include "Graphs/MGraph.h"
#include "Poses/Library/FPoseSteps.h"
#include "Properties/PropertiesTypes.h"
#include "World/MWorld.h"

// The length of a step of the preview, and the most time that a frame takes from the clock, in seconds
static constexpr float StepSeconds = 1.0f / 60.0f;
static constexpr float MostSeconds = 0.1f;

// How long the arrow that led to a state stays lit, in seconds
static constexpr float ArrowSeconds = 0.7f;

void FAnimationGraphPane::Read(FAnimationGraphPaneData& Data, const FAnimationGraph& Graph)
{
    // Its values follow nothing, as there is no entity: a person sets them
    const TSharedPtr<const FAnimationProgram> Program = FAnimationPrograms::Make(Graph, nullptr);
    const FAnimatorSave Saved = Data.Preview.Program.IsValid() ? FAnimationGraphStates::Save(Data.Preview) : FAnimatorSave();
    FAnimationGraphStates::Begin(Data.Preview, Program);
    FAnimationGraphStates::Restore(Data.Preview, Saved);
    Data.Shown = FAnimatorStateComponent();
    Data.bMeasured = false;
}

void FAnimationGraphPane::Restart(FAnimationGraphPaneData& Data)
{
    FAnimationGraphStates::Begin(Data.Preview, TSharedPtr<const FAnimationProgram>(Data.Preview.Program));
    Data.Shown = FAnimatorStateComponent();
    Data.bPlaying = true;
}

void FAnimationGraphPane::Update(FAnimationGraphPaneData& Data, MEditorContext& Editor)
{
    // The selected character, or else the first one with this graph
    Data.Live = MEntity();
    if (Editor.IsPlaying())
    {
        const MEntity Selected = Editor.GetSelection();
        Editor.GetShownWorld().Each<FAnimatorComponent>([&Data, Selected](MEntity Entity, const FAnimatorComponent& Animator)
        {
            const bool bFits = Animator.Graph == Data.Asset && Entity.HasComponent<FAnimationGraphStateComponent>();
            if (bFits && (!Data.Live.IsValid() || Entity == Selected))
            {
                Data.Live = Entity;
            }
        });
    }
    MAnimationSets& Sets = Editor.GetApplication().GetSubsystem<MAnimationSets>();
    const FAnimationSet* const Set = FindSet(Data, Editor);
    if (Set != nullptr && !Set->Model.IsValid() && (!Data.bMeasured || Data.MeasuredAt != Sets.GetForgetCount()))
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
    const bool bReady = Set != nullptr && Data.Preview.Program.IsValid() && TakeModel(Data, *Set, Sets);
    const bool bMoves = bReady && Data.bPlaying && !Data.Live.IsValid();
    for (; bMoves && Data.Rest >= StepSeconds; Data.Rest -= StepSeconds)
    {
        Step(Data, *Set, Sets, StepSeconds);
    }
    Data.Rest = bMoves ? Data.Rest : 0.0f;
    PoseModel(Data, Editor, Set);
}

bool FAnimationGraphPane::TakeModel(FAnimationGraphPaneData& Data, const FAnimationSet& Set, MAnimationSets& Sets)
{
    const TSharedPtr<const FMeshData> Mesh = Set.Model.IsValid() && Sets.IsReady(Set) ? Sets.FindModel(Set.Model) : nullptr;
    if (Data.Preview.Mesh != Mesh)
    {
        // The poses of another model do not fit this one
        FAnimationGraphStates::ForgetPoses(Data.Preview);
        Data.Preview.Mesh = Mesh;
    }
    return !Set.Model.IsValid() || Mesh.IsValid();
}

void FAnimationGraphPane::PoseModel(FAnimationGraphPaneData& Data, MEditorContext& Editor, const FAnimationSet* Set)
{
    if (Set == nullptr || !Set->Model.IsValid())
    {
        Data.Scene.Reset();
        return;
    }
    if (!Data.Scene.IsValid())
    {
        Data.Scene = MakeUnique<MPreviewScene>(Editor.GetApplication());
    }

    // The character of the game with what it wears, or else the model of the set
    if (const FStaticMeshComponent* const Model = Data.Live.IsValid() ? Data.Live.FindComponent<FStaticMeshComponent>() : nullptr)
    {
        const FPoseComponent* const Pose = Data.Live.FindComponent<FPoseComponent>();
        Data.Scene->ShowMesh(Model->Mesh, Model->Material);
        Data.Scene->SetPose(Pose != nullptr ? Pose->Pose : nullptr);
        return;
    }
    const FAnimationGraphStateComponent& State = Data.Preview;
    Data.Scene->ShowMesh(Set->Model);
    if (State.Mesh.IsValid() && State.Steps.IsValidIndex(State.Shown.Pose))
    {
        Data.Scene->SetPose(FPoseSteps::MakePose(State.Steps, State.Shown.Pose, State.Mesh));
    }
}

void FAnimationGraphPane::Step(FAnimationGraphPaneData& Data, const FAnimationSet& Set, MAnimationSets& Sets, float Seconds)
{
    // What notifies do needs a scene, so they only say here that they happened
    TArray<FNotifyCall> Calls;
    TArray<FAnimatorTold> Told;
    FAnimationGraphStateComponent& State = Data.Preview;
    FAnimationGraphStates::BeginStep(State, MEntity());
    MAnimationRun(State, Set, Sets, FAnimationNotifyRun(), Data.Shown.Main.Direction, Calls, Told).Step(Seconds);
    FAnimationGraphStates::EndStep(State, Seconds, Calls, 0);
    FAnimatorPlays::Take(Data.Shown, State, Set, FVector2(1.0f, 0.0f));
}

const FAnimationGraphStateComponent* FAnimationGraphPane::FindState(const FAnimationGraphPaneData& Data)
{
    const FAnimationGraphStateComponent* const Live = Data.Live.IsValid() ? Data.Live.FindComponent<FAnimationGraphStateComponent>() : nullptr;
    const FAnimationGraphStateComponent* const Shown = Live != nullptr ? Live : &Data.Preview;
    return Shown->Program.IsValid() ? Shown : nullptr;
}

FAnimationGraphStateComponent* FAnimationGraphPane::EditState(FAnimationGraphPaneData& Data)
{
    FAnimationGraphStateComponent* const Live = Data.Live.IsValid() ? Data.Live.FindComponentToEdit<FAnimationGraphStateComponent>() : nullptr;
    FAnimationGraphStateComponent* const Shown = Live != nullptr ? Live : &Data.Preview;
    return Shown->Program.IsValid() ? Shown : nullptr;
}

const FAnimationSet* FAnimationGraphPane::FindSet(const FAnimationGraphPaneData& Data, MEditorContext& Editor)
{
    const FAnimatorComponent* const Animator = Data.Live.IsValid() ? Data.Live.FindComponent<FAnimatorComponent>() : nullptr;
    const FAnimationGraphStateComponent* const State = FindState(Data);
    const FAssetId Own = State != nullptr ? State->Program->Source.Set : FAssetId();
    return Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(Animator != nullptr && Animator->Set.IsValid() ? Animator->Set : Own);
}

void FAnimationGraphPane::SetValue(FAnimationGraphPaneData& Data, int32 Place, const FNamedValue& Value)
{
    FAnimationGraphStateComponent* const State = EditState(Data);
    const int32 At = FAnimationGraphStateComponent::FirstValue + Place;
    if (State != nullptr && State->Values.IsValidIndex(At))
    {
        State->Values[At].Number = Value.Number;
        State->Values[At].Text = Value.Text;
        State->Values[At].Place = Value.Place;
        FAnimationGraphStates::Hold(*State, At);
    }
}

void FAnimationGraphPane::Go(FAnimationGraphPaneData& Data, int32 Place)
{
    if (FAnimationGraphStateComponent* const State = EditState(Data); State != nullptr && State->Program->Nodes.IsValidIndex(Place))
    {
        FAnimationGraphStates::Go(*State, Place);
    }
}

void FAnimationGraphPane::PlayOver(FAnimationGraphPaneData& Data, int32 Slot, FStringView Sequence)
{
    FAnimationGraphStateComponent* const State = EditState(Data);
    if (State == nullptr || !State->Overs.IsValidIndex(Slot))
    {
        return;
    }
    if (Sequence.IsEmpty())
    {
        (void)FAnimationGraphStates::StopOver(*State, Slot);
        return;
    }
    FAnimationGraphStates::PlayOver(*State, Slot, Sequence, FPlayOver());
}

void FAnimationGraphPane::Light(const FAnimationGraphPaneData& Data, FGraphPicture& Picture)
{
    const FAnimationGraphStateComponent* const State = FindState(Data);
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

        // A state runs while its machine is in it, and any other node when it ran in the last step. One that something plays over is not lit
        const FAnimationMemory& Memory = State->Memories[Index];
        const FAnimationMemory* const Machine = Node.Holder != IndexNone && Program.Nodes[Node.Holder].bMachine ? &State->Memories[Node.Holder] : nullptr;
        const bool bState = Node.bState && Machine != nullptr;
        const FAnimationMemory& Runs = bState ? *Machine : Memory;
        Box->bLit = Runs.LastRun == State->Step && !Runs.bUnseen && (!bState || Runs.Choice == Index);
        if (Box->bLit)
        {
            Box->Progress = GetShare(Runs.Output.Play);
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

TResult<FString> FAnimationGraphPane::MakeParts(const MGraph& Graph, FStringView Sequence, FStringView Level)
{
    // The node that the level lies in says what fits; a group on the way changes nothing
    const FAnimationGraph& Animation = *static_cast<const FAnimationGraph*>(Graph.GetObject());
    EAnimationLevel Kind = EAnimationLevel::Graph;
    for (const FString& Id : FGraphLevels::GetPath(Graph, Level))
    {
        const int32 Index = Graph.FindNode(Id);
        const FAnimationNode* const Node = Index != IndexNone ? Animation.Nodes[Index].Value.Get() : nullptr;
        Kind = Node != nullptr ? Node->GetInside().Get(Kind) : Kind;
    }

    // The new parts are made in a graph of their own
    FAnimationGraph Parts;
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
    for (FAnimationGraphNode& Node : Parts.Nodes)
    {
        if (FPlayNode* const Play = Node.Value.Find<FPlayNode>())
        {
            Play->Sequence = FString(Sequence);
        }
        if (FStateNode* const State = Node.Value.Find<FStateNode>())
        {
            // No two states have one name
            const auto IsUsed = [&Animation](const FString& Name)
            {
                return Animation.Nodes.ContainsByPredicate([&Name](const FAnimationGraphNode& Each)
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

void FAnimationGraphPane::Check(MEditorContext& Editor, const MGraph& Graph, TArray<FGraphProblem>& Out)
{
    const FAnimationGraph& Animation = *static_cast<const FAnimationGraph*>(Graph.GetObject());
    if (!Animation.Set.IsValid())
    {
        Out.Add(FGraphProblem(FString(), "It has no animation set, so an Animator must have one"));
        return;
    }
    const FAnimationSet* const Set = Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(Animation.Set);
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
    const TSharedPtr<const FMeshData> Mesh = Editor.GetApplication().GetSubsystem<MAnimationSets>().FindModel(Set->Model);
    for (const FAnimationGraphNode& Node : Animation.Nodes)
    {
        if (!Node.Value.IsSet())
        {
            continue;
        }
        const EAnimationArt Art = Node.Value.Get()->GetArt();
        if (Art == EAnimationArt::Pictures && Set->Model.IsValid())
        {
            Out.Add(FGraphProblem(Node.Id, "It works only on characters made of pictures, and the animation set has a model"));
        }
        if (Art == EAnimationArt::Models && !Set->Model.IsValid())
        {
            Out.Add(FGraphProblem(Node.Id, "It works only on characters with a model, and the animation set has pictures"));
        }
        TArray<FString> Sequences;
        Node.Value.Get()->AddSequenceNames(Sequences);
        for (const FString& Sequence : Sequences)
        {
            CheckName(Node.Id, Sequence);
        }
        TArray<FString> Bones;
        Node.Value.Get()->AddBoneNames(Bones);
        for (const FString& Bone : Bones)
        {
            // While the model is read nobody knows its bones
            if (Mesh.IsValid() && !Bone.IsEmpty() && !Mesh->Nodes.ContainsByPredicate([&Bone](const FMeshNode& Each) { return Each.Name == Bone; }))
            {
                Out.Add(FGraphProblem(Node.Id, FString::Format("The model has no bone called {}", Bone)));
            }
        }
        const FLayersNode* const Layers = Node.Value.Find<FLayersNode>();
        for (int32 Index = 0; Layers != nullptr && Index < Layers->Layers.Num(); ++Index)
        {
            const FString& Layer = Layers->Layers[Index].Layer;
            if (!Layer.IsEmpty() && !Set->Layers.Contains(Layer))
            {
                Out.Add(FGraphProblem(Node.Id, FString::Format("The animation set has no layer called {}", Layer)));
            }
        }
    }
    for (const FAnimationArrow& Arrow : Animation.Links)
    {
        CheckName(Arrow.Id, Arrow.Between);
    }
}

/** The graph that the field Row is a part of, or null */
static const FAnimationGraph* FindGraph(const FPropertyRowView& Row)
{
    const bool bGraph = Row.Whole != nullptr && Row.WholeStruct == &FReflection::GetStruct<FAnimationGraph>();
    return bGraph ? static_cast<const FAnimationGraph*>(Row.Whole) : nullptr;
}

TOptional<TArray<FString>> FAnimationGraphPane::GetSequences(MEditorContext& Editor, const FPropertyRowView& Row)
{
    const FAnimationGraph* const Graph = FindGraph(Row);
    const FAnimationSet* const Set = Graph != nullptr ? Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(Graph->Set) : nullptr;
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

TOptional<TArray<FString>> FAnimationGraphPane::GetBones(MEditorContext& Editor, const FPropertyRowView& Row)
{
    const FAnimationGraph* const Graph = FindGraph(Row);
    MAnimationSets& Sets = Editor.GetApplication().GetSubsystem<MAnimationSets>();
    const FAnimationSet* const Set = Graph != nullptr ? Sets.FindSet(Graph->Set) : nullptr;
    const TSharedPtr<const FMeshData> Mesh = Set != nullptr ? Sets.FindModel(Set->Model) : nullptr;
    if (!Mesh.IsValid())
    {
        return {};
    }

    // What has corners of its own is a part, and no bone that something hangs from
    TArray<FString> Names;
    for (int32 Index = 0; Index < Mesh->Nodes.Num(); ++Index)
    {
        if (Mesh->Nodes[Index].bSocket || Mesh->Bones.ContainsByPredicate([Index](const FMeshBone& Bone) { return Bone.Node == Index; }))
        {
            Names.Add(Mesh->Nodes[Index].Name);
        }
    }
    return Names;
}

TOptional<TArray<FString>> FAnimationGraphPane::GetValues(const FPropertyRowView& Row, TArrayView<const EValueKind> Kinds)
{
    const FAnimationGraph* const Graph = FindGraph(Row);
    if (Graph == nullptr)
    {
        return {};
    }
    TArray<FString> Names;
    for (const FAnimationValue& Value : Graph->Values)
    {
        if (Kinds.Contains(Value.Kind))
        {
            Names.Add(Value.Name);
        }
    }
    return Names;
}

TOptional<TArray<FString>> FAnimationGraphPane::GetLayers(MEditorContext& Editor, const FPropertyRowView& Row)
{
    const FAnimationGraph* const Graph = FindGraph(Row);
    const FAnimationSet* const Set = Graph != nullptr ? Editor.GetApplication().GetSubsystem<MAnimationSets>().FindSet(Graph->Set) : nullptr;
    return Set != nullptr ? TOptional<TArray<FString>>(Set->Layers) : TOptional<TArray<FString>>();
}

TOptional<TArray<FString>> FAnimationGraphPane::GetResults(const FPropertyRowView& Row)
{
    const FAnimationGraph* const Graph = FindGraph(Row);
    if (Graph == nullptr)
    {
        return {};
    }

    // A field does not know its node, so these are all that some level can use; the check says when one lies elsewhere
    TArray<FString> Names;
    for (const FAnimationGraphNode& Node : Graph->Nodes)
    {
        const FAnimationNode* const Value = Node.Value.Get();
        const FString Name = Value != nullptr && Value->GetLevel() == EAnimationLevel::Graph ? FString(Value->GetName()) : FString();
        if (!Name.IsEmpty() && !Names.Contains(Name))
        {
            Names.Add(Name);
        }
    }
    return Names;
}

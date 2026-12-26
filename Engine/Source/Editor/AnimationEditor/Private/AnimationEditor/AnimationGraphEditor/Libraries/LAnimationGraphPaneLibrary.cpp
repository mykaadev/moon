#include "AnimationEditor/AnimationGraphEditor/Libraries/LAnimationGraphPaneLibrary.h"

#include "Animation/AnimationGraphs/Libraries/LAnimationGraphStatesLibrary.h"
#include "Animation/AnimationGraphs/Libraries/LAnimationProgramsLibrary.h"
#include "Animation/AnimationGraphs/Objects/MAnimationRun.h"
#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"
#include "Animation/AnimationSets/Subsystems/SAnimationSetsSubsystem.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "Animation/Animators/Components/CAnimatorStateComponent.h"
#include "Animation/Animators/Libraries/LAnimatorPlaysLibrary.h"
#include "Animation/Animators/Types/FNotifyCall.h"
#include "Animation/Poses/Libraries/LPoseStepsLibrary.h"
#include "Application/Objects/MApplication.h"
#include "Authoring/Graphs/Libraries/LGraphLevelsLibrary.h"
#include "Authoring/Graphs/Objects/MGraph.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "World/Clips/Components/CPoseComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Objects/MWorld.h"

// The length of a step of the preview, and the most time that a frame takes from the clock, in seconds
static constexpr float StepSeconds = 1.0f / 60.0f;
static constexpr float MostSeconds = 0.1f;

// How long the arrow that led to a state stays lit, in seconds
static constexpr float ArrowSeconds = 0.7f;

void LAnimationGraphPaneLibrary::Read(FAnimationGraphPaneData& Data, const FAnimationGraph& Graph)
{
    // Its values follow nothing, as there is no entity: a person sets them
    const TSharedPtr<const FAnimationProgram> Program = LAnimationProgramsLibrary::Make(Graph, nullptr);
    const FAnimatorSave Saved = Data.Preview.Program.IsValid() ? LAnimationGraphStatesLibrary::Save(Data.Preview) : FAnimatorSave();
    LAnimationGraphStatesLibrary::Begin(Data.Preview, Program);
    LAnimationGraphStatesLibrary::Restore(Data.Preview, Saved);
    Data.Shown = CAnimatorStateComponent();
    Data.bMeasured = false;
}

void LAnimationGraphPaneLibrary::Restart(FAnimationGraphPaneData& Data)
{
    LAnimationGraphStatesLibrary::Begin(Data.Preview, TSharedPtr<const FAnimationProgram>(Data.Preview.Program));
    Data.Shown = CAnimatorStateComponent();
    Data.bPlaying = true;
}

void LAnimationGraphPaneLibrary::Update(FAnimationGraphPaneData& Data, IEditorContext& Editor)
{
    // The selected character, or else the first one with this graph
    Data.Live = FEntity();
    if (Editor.IsPlaying())
    {
        const FEntity Selected = Editor.GetSelection();
        Editor.GetShownWorld().Each<CAnimatorComponent>([&Data, Selected](FEntity Entity, const CAnimatorComponent& Animator)
        {
            const bool bFits = Animator.Graph == Data.Asset && Entity.HasComponent<CAnimationGraphStateComponent>();
            if (bFits && (!Data.Live.IsValid() || Entity == Selected))
            {
                Data.Live = Entity;
            }
        });
    }
    SAnimationSetsSubsystem& Sets = Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>();
    const FAnimationSet* const Set = FindSet(Data, Editor);
    if (Set != nullptr && !Set->Model.IsValid() && (!Data.bMeasured || Data.MeasuredAt != Sets.GetForgetCount()))
    {
        Data.Room = FCharacterRoom();
        for (const FAnimationSequence& Sequence : Set->Sequences)
        {
            WCharacterWidget::Measure(Editor, *Set, Sequence, Data.Room);
        }
        Data.bMeasured = true;
        Data.MeasuredAt = Sets.GetForgetCount();
    }

    const double Clock = Editor.GetApplication().GetRunSeconds();
    Data.Rest += LMathLibrary::Min(static_cast<float>(Clock - Data.ClockBefore), MostSeconds);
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

bool LAnimationGraphPaneLibrary::TakeModel(FAnimationGraphPaneData& Data, const FAnimationSet& Set, SAnimationSetsSubsystem& Sets)
{
    const TSharedPtr<const FMeshData> Mesh = Set.Model.IsValid() && Sets.IsReady(Set) ? Sets.FindModel(Set.Model) : nullptr;
    if (Data.Preview.Mesh != Mesh)
    {
        // The poses of another model do not fit this one
        LAnimationGraphStatesLibrary::ForgetPoses(Data.Preview);
        Data.Preview.Mesh = Mesh;
    }
    return !Set.Model.IsValid() || Mesh.IsValid();
}

void LAnimationGraphPaneLibrary::PoseModel(FAnimationGraphPaneData& Data, IEditorContext& Editor, const FAnimationSet* Set)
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
    if (const CStaticMeshComponent* const Model = Data.Live.IsValid() ? Data.Live.FindComponent<CStaticMeshComponent>() : nullptr)
    {
        const CPoseComponent* const Pose = Data.Live.FindComponent<CPoseComponent>();
        Data.Scene->ShowMesh(Model->Mesh, Model->Material);
        Data.Scene->SetPose(Pose != nullptr ? Pose->Pose : nullptr);
        return;
    }
    const CAnimationGraphStateComponent& State = Data.Preview;
    Data.Scene->ShowMesh(Set->Model);
    if (State.Mesh.IsValid() && State.Steps.IsValidIndex(State.Shown.Pose))
    {
        Data.Scene->SetPose(LPoseStepsLibrary::MakePose(State.Steps, State.Shown.Pose, State.Mesh));
    }
}

void LAnimationGraphPaneLibrary::Step(FAnimationGraphPaneData& Data, const FAnimationSet& Set, SAnimationSetsSubsystem& Sets, float Seconds)
{
    // What notifies do needs a scene, so they only say here that they happened
    TArray<FNotifyCall> Calls;
    TArray<FAnimatorTold> Told;
    CAnimationGraphStateComponent& State = Data.Preview;
    LAnimationGraphStatesLibrary::BeginStep(State, FEntity());
    MAnimationRun(State, Set, Sets, FAnimationNotifyRun(), Data.Shown.Main.Direction, Calls, Told).Step(Seconds);
    LAnimationGraphStatesLibrary::EndStep(State, Seconds, Calls, 0);
    LAnimatorPlaysLibrary::Take(Data.Shown, State, Set, FVector2(1.0f, 0.0f));
}

const CAnimationGraphStateComponent* LAnimationGraphPaneLibrary::FindState(const FAnimationGraphPaneData& Data)
{
    const CAnimationGraphStateComponent* const Live = Data.Live.IsValid() ? Data.Live.FindComponent<CAnimationGraphStateComponent>() : nullptr;
    const CAnimationGraphStateComponent* const Shown = Live != nullptr ? Live : &Data.Preview;
    return Shown->Program.IsValid() ? Shown : nullptr;
}

CAnimationGraphStateComponent* LAnimationGraphPaneLibrary::EditState(FAnimationGraphPaneData& Data)
{
    CAnimationGraphStateComponent* const Live = Data.Live.IsValid() ? Data.Live.FindComponentToEdit<CAnimationGraphStateComponent>() : nullptr;
    CAnimationGraphStateComponent* const Shown = Live != nullptr ? Live : &Data.Preview;
    return Shown->Program.IsValid() ? Shown : nullptr;
}

const FAnimationSet* LAnimationGraphPaneLibrary::FindSet(const FAnimationGraphPaneData& Data, IEditorContext& Editor)
{
    const CAnimatorComponent* const Animator = Data.Live.IsValid() ? Data.Live.FindComponent<CAnimatorComponent>() : nullptr;
    const CAnimationGraphStateComponent* const State = FindState(Data);
    const FAssetId Own = State != nullptr ? State->Program->Source.Set : FAssetId();
    return Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>().FindSet(Animator != nullptr && Animator->Set.IsValid() ? Animator->Set : Own);
}

void LAnimationGraphPaneLibrary::SetValue(FAnimationGraphPaneData& Data, int32 Place, const FNamedValue& Value)
{
    CAnimationGraphStateComponent* const State = EditState(Data);
    const int32 At = CAnimationGraphStateComponent::FirstValue + Place;
    if (State != nullptr && State->Values.IsValidIndex(At))
    {
        State->Values[At].Number = Value.Number;
        State->Values[At].Text = Value.Text;
        State->Values[At].Place = Value.Place;
        LAnimationGraphStatesLibrary::Hold(*State, At);
    }
}

void LAnimationGraphPaneLibrary::Go(FAnimationGraphPaneData& Data, int32 Place)
{
    if (CAnimationGraphStateComponent* const State = EditState(Data); State != nullptr && State->Program->Nodes.IsValidIndex(Place))
    {
        LAnimationGraphStatesLibrary::Go(*State, Place);
    }
}

void LAnimationGraphPaneLibrary::PlayOver(FAnimationGraphPaneData& Data, int32 Slot, FStringView Sequence)
{
    CAnimationGraphStateComponent* const State = EditState(Data);
    if (State == nullptr || !State->Overs.IsValidIndex(Slot))
    {
        return;
    }
    if (Sequence.IsEmpty())
    {
        (void)LAnimationGraphStatesLibrary::StopOver(*State, Slot);
        return;
    }
    LAnimationGraphStatesLibrary::PlayOver(*State, Slot, Sequence, FPlayOver());
}

void LAnimationGraphPaneLibrary::Light(const FAnimationGraphPaneData& Data, FGraphPicture& Picture)
{
    const CAnimationGraphStateComponent* const State = FindState(Data);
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

TResult<FString> LAnimationGraphPaneLibrary::MakeParts(const MGraph& Graph, FStringView Sequence, FStringView Level)
{
    // The node that the level lies in says what fits; a group on the way changes nothing
    const FAnimationGraph& Animation = *static_cast<const FAnimationGraph*>(Graph.GetObject());
    EAnimationLevel Kind = EAnimationLevel::Graph;
    for (const FString& Id : LGraphLevelsLibrary::GetPath(Graph, Level))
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

void LAnimationGraphPaneLibrary::Check(IEditorContext& Editor, const MGraph& Graph, TArray<FGraphProblem>& Out)
{
    const FAnimationGraph& Animation = *static_cast<const FAnimationGraph*>(Graph.GetObject());
    if (!Animation.Set.IsValid())
    {
        Out.Add(FGraphProblem(FString(), "It has no animation set, so an Animator must have one"));
        return;
    }
    const FAnimationSet* const Set = Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>().FindSet(Animation.Set);
    if (Set == nullptr)
    {
        Out.Add(FGraphProblem(FString(), "Its animation set cannot be read"));
        return;
    }
    const auto CheckName = [Set, &Out](const FString& Part, const FString& Sequence)
    {
        if (!Sequence.IsEmpty() && LAnimationSetsLibrary::FindSequence(*Set, Sequence) == nullptr)
        {
            Out.Add(FGraphProblem(Part, FString::Format("The animation set has no sequence called {}", Sequence)));
        }
    };
    const TSharedPtr<const FMeshData> Mesh = Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>().FindModel(Set->Model);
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
    const bool bGraph = Row.Whole != nullptr && Row.WholeStruct == &LReflectionLibrary::GetStruct<FAnimationGraph>();
    return bGraph ? static_cast<const FAnimationGraph*>(Row.Whole) : nullptr;
}

TOptional<TArray<FString>> LAnimationGraphPaneLibrary::GetSequences(IEditorContext& Editor, const FPropertyRowView& Row)
{
    const FAnimationGraph* const Graph = FindGraph(Row);
    const FAnimationSet* const Set = Graph != nullptr ? Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>().FindSet(Graph->Set) : nullptr;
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

TOptional<TArray<FString>> LAnimationGraphPaneLibrary::GetBones(IEditorContext& Editor, const FPropertyRowView& Row)
{
    const FAnimationGraph* const Graph = FindGraph(Row);
    SAnimationSetsSubsystem& Sets = Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>();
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

TOptional<TArray<FString>> LAnimationGraphPaneLibrary::GetValues(const FPropertyRowView& Row, TArrayView<const EValueKind> Kinds)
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

TOptional<TArray<FString>> LAnimationGraphPaneLibrary::GetLayers(IEditorContext& Editor, const FPropertyRowView& Row)
{
    const FAnimationGraph* const Graph = FindGraph(Row);
    const FAnimationSet* const Set = Graph != nullptr ? Editor.GetApplication().GetSubsystem<SAnimationSetsSubsystem>().FindSet(Graph->Set) : nullptr;
    return Set != nullptr ? TOptional<TArray<FString>>(Set->Layers) : TOptional<TArray<FString>>();
}

TOptional<TArray<FString>> LAnimationGraphPaneLibrary::GetResults(const FPropertyRowView& Row)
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

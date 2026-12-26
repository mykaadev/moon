#include "Animation/Animators/Libraries/LAnimatorsLibrary.h"

#include "Animation/AnimationGraphs/Libraries/LAnimationGraphStatesLibrary.h"
#include "Animation/AnimationGraphs/Libraries/LAnimationProgramsLibrary.h"
#include "Animation/AnimationGraphs/Objects/MAnimationRun.h"
#include "Animation/AnimationGraphs/Subsystems/SAnimationGraphsSubsystem.h"
#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"
#include "Animation/AnimationSets/Subsystems/SAnimationSetsSubsystem.h"
#include "Animation/AnimationSets/Types/AnimationNotifies.h"
#include "Animation/Animators/Components/CAnimationLayerComponent.h"
#include "Animation/Animators/Components/CAnimatorComponent.h"
#include "Animation/Animators/Components/CAnimatorStateComponent.h"
#include "Animation/Animators/Libraries/LAnimatorPlaysLibrary.h"
#include "Animation/Animators/Subsystems/SAnimatorsSubsystem.h"
#include "Animation/Animators/Types/FAnimatorSkin.h"
#include "Animation/Poses/Libraries/LPoseStepsLibrary.h"
#include "Animation/Poses/Types/FSequenceClip.h"
#include "Assets/Meshes/Libraries/LMeshPosesLibrary.h"
#include "World/Components/CSpriteComponent.h"
#include "World/Components/CStaticMeshComponent.h"
#include "World/Objects/MSession.h"
#include "World/Objects/MWorld.h"
#include "World/Types/FScenePlane.h"

bool LAnimatorsLibrary::Play(FEntity Entity, FStringView Sequence, float Speed)
{
    const CAnimatorComponent* const Animator = Entity.FindComponent<CAnimatorComponent>();
    if (Animator == nullptr)
    {
        return false;
    }
    if (Animator->Sequence != Sequence || Animator->Speed != Speed || !Animator->bPlaying)
    {
        CAnimatorComponent& Changed = Entity.EditComponent<CAnimatorComponent>();
        Changed.Sequence = FString(Sequence);
        Changed.Speed = Speed;
        Changed.bPlaying = true;
    }
    return true;
}

bool LAnimatorsLibrary::Restart(FEntity Entity, FStringView Sequence, float Speed)
{
    if (!Play(Entity, Sequence, Speed))
    {
        return false;
    }

    Entity.FindOrAddComponent<CAnimatorStateComponent>().bRestart = true;
    return true;
}

const FAnimationSet* LAnimatorsLibrary::FindSet(FEntity Entity)
{
    const CAnimatorComponent* const Animator = Entity.FindComponent<CAnimatorComponent>();
    SAnimationSetsSubsystem* const Sets = Animator != nullptr ? Entity.GetWorld()->FindSubsystem<SAnimationSetsSubsystem>() : nullptr;
    const CAnimationGraphStateComponent* const State = Sets != nullptr && !Animator->Set.IsValid() ? LAnimationGraphStatesLibrary::FindOrMake(Entity) : nullptr;
    return Sets != nullptr ? Sets->FindSet(State != nullptr ? State->Program->Source.Set : Animator->Set) : nullptr;
}

bool LAnimatorsLibrary::PlayOver(FEntity Entity, FStringView Sequence, const FPlayOver& How)
{
    CAnimationGraphStateComponent* const State = LAnimationGraphStatesLibrary::FindOrMake(Entity);
    const int32 Slot = State != nullptr ? LAnimationProgramsLibrary::FindSlot(*State->Program, How.Slot) : IndexNone;
    const FAnimationSet* const Set = Slot != IndexNone ? FindSet(Entity) : nullptr;
    if (Set == nullptr || LAnimationSetsLibrary::FindSequence(*Set, Sequence) == nullptr)
    {
        return false;
    }
    LAnimationGraphStatesLibrary::PlayOver(*State, Slot, Sequence, How);
    return true;
}

bool LAnimatorsLibrary::StopOver(FEntity Entity, FStringView Slot)
{
    CAnimationGraphStateComponent* const State = Entity.FindComponentToEdit<CAnimationGraphStateComponent>();
    const int32 Place = State != nullptr && State->Program.IsValid() ? LAnimationProgramsLibrary::FindSlot(*State->Program, Slot) : IndexNone;
    return Place != IndexNone && LAnimationGraphStatesLibrary::StopOver(*State, Place);
}

FString LAnimatorsLibrary::GetOver(FEntity Entity, FStringView Slot)
{
    const CAnimationGraphStateComponent* const State = Entity.FindComponent<CAnimationGraphStateComponent>();
    const int32 Place = State != nullptr && State->Program.IsValid() ? LAnimationProgramsLibrary::FindSlot(*State->Program, Slot) : IndexNone;
    return Place != IndexNone ? State->Overs[Place].Sequence : FString();
}

FNamedValue* LAnimatorsLibrary::FindValue(FEntity Entity, FStringView Name, EValueKind Kind)
{
    CAnimationGraphStateComponent* const State = LAnimationGraphStatesLibrary::FindOrMake(Entity);
    int32 Place = IndexNone;
    FNamedValue* const Value = State != nullptr ? LAnimationGraphStatesLibrary::FindValue(*State, Name, Place) : nullptr;
    return Value != nullptr && Value->Kind == Kind ? Value : nullptr;
}

bool LAnimatorsLibrary::SetNumber(FEntity Entity, FStringView Name, float Value)
{
    FNamedValue* const Found = FindValue(Entity, Name, EValueKind::Number);
    if (Found != nullptr)
    {
        Found->Number.X = Value;
    }
    return Found != nullptr;
}

bool LAnimatorsLibrary::SetFlag(FEntity Entity, FStringView Name, bool bValue)
{
    FNamedValue* const Found = FindValue(Entity, Name, EValueKind::Flag);
    if (Found != nullptr)
    {
        Found->Number.X = bValue ? 1.0f : 0.0f;
    }
    return Found != nullptr;
}

bool LAnimatorsLibrary::SetText(FEntity Entity, FStringView Name, FStringView Value)
{
    FNamedValue* const Found = FindValue(Entity, Name, EValueKind::Text);
    if (Found != nullptr && Found->Text != Value)
    {
        Found->Text = FString(Value);
    }
    return Found != nullptr;
}

bool LAnimatorsLibrary::SetDirection(FEntity Entity, FStringView Name, FVector2 Value)
{
    FNamedValue* const Found = FindValue(Entity, Name, EValueKind::Direction);
    if (Found != nullptr)
    {
        Found->Number = Value;
    }
    return Found != nullptr;
}

bool LAnimatorsLibrary::SetPlace(FEntity Entity, FStringView Name, const FVector& Value)
{
    FNamedValue* const Found = FindValue(Entity, Name, EValueKind::Place);
    if (Found != nullptr)
    {
        Found->Place = Value;
    }
    return Found != nullptr;
}

TResult<void> LAnimatorsLibrary::SetValue(FEntity Entity, FStringView Name, FStringView Text)
{
    CAnimationGraphStateComponent* const State = LAnimationGraphStatesLibrary::FindOrMake(Entity);
    if (State == nullptr)
    {
        return MakeError("'{}' has no Animator with a graph.", Entity.GetName());
    }
    int32 Place = IndexNone;
    FNamedValue* const Value = LAnimationGraphStatesLibrary::FindValue(*State, Name, Place);
    if (Value == nullptr)
    {
        return MakeError("The graph of '{}' has no value called {}.", Entity.GetName(), Name);
    }
    ENGINE_RETURN_IF_ERROR(Value->Read(Text));
    LAnimationGraphStatesLibrary::Hold(*State, Place);
    return {};
}

bool LAnimatorsLibrary::Fire(FEntity Entity, FStringView Name)
{
    CAnimationGraphStateComponent* const State = LAnimationGraphStatesLibrary::FindOrMake(Entity);
    int32 Place = IndexNone;
    FNamedValue* const Value = State != nullptr ? LAnimationGraphStatesLibrary::FindValue(*State, Name, Place) : nullptr;
    if (Value == nullptr || Value->Kind != EValueKind::Trigger)
    {
        return false;
    }
    Value->Number.X = 1.0f;
    LAnimationGraphStatesLibrary::Hold(*State, Place);
    return true;
}

bool LAnimatorsLibrary::Go(FEntity Entity, FStringView State)
{
    CAnimationGraphStateComponent* const Graph = LAnimationGraphStatesLibrary::FindOrMake(Entity);
    const int32 Place = Graph != nullptr ? LAnimationProgramsLibrary::FindState(*Graph->Program, State) : IndexNone;
    if (Place == IndexNone)
    {
        return false;
    }
    LAnimationGraphStatesLibrary::Go(*Graph, Place);
    return true;
}

bool LAnimatorsLibrary::IsIn(FEntity Entity, FStringView State)
{
    return GetStates(Entity).Contains(FString(State));
}

TArray<FString> LAnimatorsLibrary::GetStates(FEntity Entity)
{
    const CAnimationGraphStateComponent* const State = Entity.FindComponent<CAnimationGraphStateComponent>();
    return State != nullptr && State->Program.IsValid() ? LAnimationGraphStatesLibrary::GetStates(*State) : TArray<FString>();
}

TArray<FNamedValue> LAnimatorsLibrary::GetValues(FEntity Entity)
{
    const CAnimationGraphStateComponent* const State = Entity.FindComponent<CAnimationGraphStateComponent>();
    TArray<FNamedValue> Values;
    for (int32 Index = CAnimationGraphStateComponent::FirstValue; State != nullptr && Index < State->Values.Num(); ++Index)
    {
        Values.Add(State->Values[Index]);
    }
    return Values;
}

TArray<FString> LAnimatorsLibrary::Explain(FEntity Entity)
{
    const CAnimationGraphStateComponent* const State = Entity.FindComponent<CAnimationGraphStateComponent>();
    return State != nullptr && State->Program.IsValid() ? LAnimationGraphStatesLibrary::Explain(*State, Entity) : TArray<FString>();
}

FAnimatorSave LAnimatorsLibrary::Save(FEntity Entity)
{
    const CAnimationGraphStateComponent* const State = Entity.FindComponent<CAnimationGraphStateComponent>();
    return State != nullptr && State->Program.IsValid() ? LAnimationGraphStatesLibrary::Save(*State) : FAnimatorSave();
}

bool LAnimatorsLibrary::Restore(FEntity Entity, const FAnimatorSave& Saved)
{
    CAnimationGraphStateComponent* const State = LAnimationGraphStatesLibrary::FindOrMake(Entity);
    if (State != nullptr)
    {
        LAnimationGraphStatesLibrary::Restore(*State, Saved);
    }
    return State != nullptr;
}

void LAnimatorsLibrary::Face(FEntity Entity, FVector2 Facing)
{
    if (Facing.Length() > 0.0001f && Entity.HasComponent<CAnimatorComponent>())
    {
        (void)Entity.SetIfChanged(&CAnimatorComponent::Facing, Facing);
    }
}

void LAnimatorsLibrary::Dress(FEntity Entity, FStringView Layer, FAssetId Set)
{
    CAnimatorComponent* const Animator = Entity.FindComponentToEdit<CAnimatorComponent>();
    if (Animator == nullptr)
    {
        return;
    }
    Animator->Skins.RemoveAll([Layer](const FAnimatorSkin& Skin) { return Skin.Layer == Layer; });
    if (Set.IsValid())
    {
        FAnimatorSkin& Skin = Animator->Skins.Emplace();
        Skin.Layer = FString(Layer);
        Skin.Set = Set;
    }
}

FAnimatorNow LAnimatorsLibrary::GetNow(FEntity Entity, FStringView Layer)
{
    FAnimatorNow Now;
    const CAnimatorStateComponent* const State = Entity.FindComponent<CAnimatorStateComponent>();
    SAnimationSetsSubsystem* const Sets = State != nullptr ? Entity.GetWorld()->FindSubsystem<SAnimationSetsSubsystem>() : nullptr;
    if (const FAnimationSet* const Set = Sets != nullptr ? Sets->FindSet(State->Set) : nullptr)
    {
        const FAnimatorPlay& Shown = Layer.IsEmpty() ? State->Main : LAnimatorPlaysLibrary::Find(*State, *Set, Layer);
        Now.Sequence = Shown.Play.Sequence;
        Now.Time = Shown.Play.Time;
        Now.Length = Shown.Length;
        Now.Rounds = Shown.Play.Rounds;
        Now.Direction = Shown.Direction;
        Now.bDone = Shown.Play.bDone;
    }
    return Now;
}

TArray<FAnimatorBox> LAnimatorsLibrary::FindBoxes(FEntity Entity, FStringView Name)
{
    TArray<FAnimatorBox> Boxes;
    const CAnimatorStateComponent* const State = Entity.FindComponent<CAnimatorStateComponent>();
    SAnimationSetsSubsystem* const Sets = State != nullptr ? Entity.GetWorld()->FindSubsystem<SAnimationSetsSubsystem>() : nullptr;
    const FAnimationSet* const Set = Sets != nullptr ? Sets->FindSet(State->Set) : nullptr;
    if (Set == nullptr)
    {
        return Boxes;
    }
    const FScenePlane Plane = FScenePlane::Of(*Entity.GetWorld());
    const FTransform Place = Entity.ComputeWorldTransform();
    const auto AddBoxes = [&Boxes, &Plane, &Place, Set, Name](const FAnimatorPlay& Shown)
    {
        const FAnimationSequence* const Sequence = LAnimationSetsLibrary::FindSequence(*Set, Shown.Play.Sequence);
        for (const int32 Index : Shown.Play.Open)
        {
            const FBoxNotify* const Box = Sequence != nullptr && Sequence->Notifies.IsValidIndex(Index) ? Sequence->Notifies[Index].Value.Find<FBoxNotify>() : nullptr;
            if (Box != nullptr && (Name.IsEmpty() || Box->Name == Name))
            {
                FAnimatorBox& Added = Boxes.Emplace();
                Added.Name = Box->Name;
                Added.Angle = Plane.ToPlaneAngle(Place.Rotation);
                Added.Size = FVector2(Box->Size.X * LMathLibrary::Abs(Place.Scale.X), Box->Size.Y * LMathLibrary::Abs(Place.Scale.Y));
                const FVector2 Away = FVector2(Box->Middle.X * Place.Scale.X * (Shown.bMirror ? -1.0f : 1.0f), Box->Middle.Y * Place.Scale.Y);
                Added.Middle = Plane.ToPlane(Place.Location) + Away.Rotated(Added.Angle);
            }
        }
    };
    AddBoxes(State->Main);
    for (int32 Index = 0; Index < State->Layers.Num(); ++Index)
    {
        // Layers can show one sequence, whose boxes are there once
        const int32 From = State->Layers[Index].From;
        const int32 First = State->Layers.IndexOfByPredicate([From](const FAnimatorPlay& Each) { return Each.From == From; });
        if (From != State->Main.From && First == Index)
        {
            AddBoxes(State->Layers[Index]);
        }
    }
    return Boxes;
}

const FAnimationSet* LAnimatorsLibrary::FindStart(FEntity Entity, MSession& Session, CAnimatorStateComponent& Shown, CAnimationGraphStateComponent& State)
{
    SAnimationSetsSubsystem& Sets = Session.GetSubsystem<SAnimationSetsSubsystem>();
    const CAnimatorComponent& Animator = Entity.GetComponent<CAnimatorComponent>();
    const TSharedPtr<const FAnimationProgram> Program =
        Animator.Graph.IsValid() ? Session.GetSubsystem<SAnimationGraphsSubsystem>().Find(Animator.Graph, Entity.GetWorld()->GetComponentTypes()) : nullptr;
    const FAnimationSet* const Set = Sets.FindSet(Program.IsValid() && !Animator.Set.IsValid() ? Program->Source.Set : Animator.Set);
    if (Set == nullptr || (Animator.Graph.IsValid() && !Program.IsValid()))
    {
        return nullptr;
    }
    if (!Program.IsValid())
    {
        Shown.Main.Play.Sequence = Animator.Sequence;
        return Set;
    }

    // The graph as it is at its start says what plays
    const CStaticMeshComponent* const Mesh = Set->Model.IsValid() ? Entity.FindComponent<CStaticMeshComponent>() : nullptr;
    LAnimationGraphStatesLibrary::Begin(State, Program);
    State.Seed = Entity.GetId().GetTypeHash();
    State.Mesh = Mesh != nullptr ? Sets.FindModel(Mesh->Mesh) : nullptr;
    FAnimationNotifyRun Where;
    Where.Entity = Entity;
    TArray<FNotifyCall> Calls;
    TArray<FAnimatorTold> Told;
    MAnimationRun(State, *Set, Sets, Where, 0, Calls, Told).Step(0.0f);
    LAnimatorPlaysLibrary::Take(Shown, State, *Set, Animator.Facing);
    return Set;
}

TSharedPtr<const FMeshPose> LAnimatorsLibrary::PoseAt(FEntity Entity, float Seconds, MSession& Session)
{
    SAnimationSetsSubsystem& Sets = Session.GetSubsystem<SAnimationSetsSubsystem>();
    const CAnimatorComponent* const Animator = Entity.FindComponent<CAnimatorComponent>();
    const CStaticMeshComponent* const Mesh = Entity.FindComponent<CStaticMeshComponent>();
    const TSharedPtr<const FMeshData> Data = Animator != nullptr && Mesh != nullptr ? Sets.FindModel(Mesh->Mesh) : nullptr;
    if (!Data.IsValid())
    {
        return nullptr;
    }
    CAnimatorStateComponent Shown;
    CAnimationGraphStateComponent State;
    const FAnimationSet* const Set = FindStart(Entity, Session, Shown, State);
    if (Set == nullptr || !Set->Model.IsValid() || !Sets.IsReady(*Set))
    {
        return nullptr;
    }
    TArray<FPoseStep> Steps;
    if (State.Steps.IsValidIndex(State.Shown.Pose))
    {
        (void)LPoseStepsLibrary::Copy(State.Steps, State.Shown.Pose, Steps);
    }
    else if (const FAnimationSequence* const Sequence = LAnimatorPlaysLibrary::FindSequence(*Set, Shown.Main))
    {
        // Without a graph, or with one that plays nothing yet
        FPoseStep Step;
        Step.Clip = Sets.FindClip(*Set, *Sequence, Data);
        Step.Length = Sets.GetLength(*Set, *Sequence);
        Step.bLoop = Sequence->bLoop;
        if (Step.Clip.IsValid())
        {
            Steps.Add(MoveTemp(Step));
        }
    }
    if (Steps.IsEmpty())
    {
        return nullptr;
    }
    LPoseStepsLibrary::Move(Steps, Animator->bPlaying ? Seconds * Animator->Speed : 0.0f);
    return LPoseStepsLibrary::MakePose(Steps, Steps.Num() - 1, Data);
}

bool LAnimatorsLibrary::ShowAt(FEntity Entity, float Seconds, MSession& Session, CSpriteComponent& Sprite)
{
    SAnimationSetsSubsystem& Sets = Session.GetSubsystem<SAnimationSetsSubsystem>();

    // Its own Animator, or that of its parent for a layer
    const CAnimationLayerComponent* const Own = Entity.FindComponent<CAnimationLayerComponent>();
    const bool bPart = Own != nullptr && !Entity.HasComponent<CAnimatorComponent>() && Entity.GetParent().IsValid();
    const FEntity Holder = bPart ? Entity.GetParent() : Entity;
    const CAnimatorComponent* const Animator = Holder.FindComponent<CAnimatorComponent>();
    if (Animator == nullptr)
    {
        return false;
    }
    const FStringView Layer = Own != nullptr ? FStringView(Own->Layer) : FStringView();
    CAnimatorStateComponent Shown;
    CAnimationGraphStateComponent State;
    const FAnimationSet* const Set = FindStart(Holder, Session, Shown, State);
    if (Set == nullptr || Set->Model.IsValid())
    {
        return false;
    }
    FAnimatorPlay Play = LAnimatorPlaysLibrary::Find(Shown, *Set, Layer);
    const FAnimationSequence* const Sequence = LAnimatorPlaysLibrary::FindSequence(*Set, Play);
    if (Sequence == nullptr)
    {
        return false;
    }

    // One that plays nothing yet stands in the first picture of its set
    const bool bStands = State.Program.IsValid() && Play.Play.Sequence.IsEmpty();
    if (!State.Program.IsValid() || bStands)
    {
        Play.Play.bLoop = Sequence->bLoop;
        LAnimatorPlaysLibrary::Turn(Play, *Sequence, Animator->Facing);
    }
    const float Speed = Animator->bPlaying && !bStands ? Animator->Speed * Play.Speed : 0.0f;
    const float Length = Sets.GetLength(*Set, *Sequence);
    const float Rounds = Length > 0.0f ? Seconds * Speed / Length : 0.0f;
    const float Share = Play.Play.bLoop ? Rounds - LMathLibrary::Floor(Rounds) : LMathLibrary::Clamp(Rounds, 0.0f, 1.0f);
    const FSequencePicture* const Picture = SAnimatorsSubsystem::ShowLayer(*Animator, *Set, *Sequence, Layer, Play.Direction, Share, Sets, Sprite);

    if (bPart)
    {
        Sprite.bWithParent = true;
        Sprite.DrawOrder = LAnimationSetsLibrary::GetPart(*Set, Layer, Picture);
    }
    return true;
}

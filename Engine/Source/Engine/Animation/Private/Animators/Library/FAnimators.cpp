#include "Animators/Library/FAnimators.h"

#include "AnimationGraphs/Library/FAnimationGraphStates.h"
#include "AnimationGraphs/Library/FAnimationPrograms.h"
#include "AnimationGraphs/MAnimationGraphs.h"
#include "AnimationGraphs/MAnimationRun.h"
#include "AnimationSets/AnimationNotifies.h"
#include "AnimationSets/Library/FAnimationSets.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/Library/FAnimatorPlays.h"
#include "Animators/MAnimators.h"
#include "Components/Data/Components.h"
#include "Meshes/Library/FMeshPoses.h"
#include "Poses/Data/FSequenceClip.h"
#include "Poses/Library/FPoseSteps.h"
#include "World/FScenePlane.h"
#include "World/MSession.h"
#include "World/MWorld.h"

bool FAnimators::Play(MEntity Entity, FStringView Sequence, float Speed)
{
    const FAnimatorComponent* const Animator = Entity.FindComponent<FAnimatorComponent>();
    if (Animator == nullptr)
    {
        return false;
    }
    if (Animator->Sequence != Sequence || Animator->Speed != Speed || !Animator->bPlaying)
    {
        FAnimatorComponent& Changed = Entity.EditComponent<FAnimatorComponent>();
        Changed.Sequence = FString(Sequence);
        Changed.Speed = Speed;
        Changed.bPlaying = true;
    }
    return true;
}

bool FAnimators::Restart(MEntity Entity, FStringView Sequence, float Speed)
{
    if (!Play(Entity, Sequence, Speed))
    {
        return false;
    }

    Entity.FindOrAddComponent<FAnimatorStateComponent>().bRestart = true;
    return true;
}

const FAnimationSet* FAnimators::FindSet(MEntity Entity)
{
    const FAnimatorComponent* const Animator = Entity.FindComponent<FAnimatorComponent>();
    MAnimationSets* const Sets = Animator != nullptr ? Entity.GetWorld()->FindSubsystem<MAnimationSets>() : nullptr;
    const FAnimationGraphStateComponent* const State = Sets != nullptr && !Animator->Set.IsValid() ? FAnimationGraphStates::FindOrMake(Entity) : nullptr;
    return Sets != nullptr ? Sets->FindSet(State != nullptr ? State->Program->Source.Set : Animator->Set) : nullptr;
}

bool FAnimators::PlayOver(MEntity Entity, FStringView Sequence, const FPlayOver& How)
{
    FAnimationGraphStateComponent* const State = FAnimationGraphStates::FindOrMake(Entity);
    const int32 Slot = State != nullptr ? FAnimationPrograms::FindSlot(*State->Program, How.Slot) : IndexNone;
    const FAnimationSet* const Set = Slot != IndexNone ? FindSet(Entity) : nullptr;
    if (Set == nullptr || FAnimationSets::FindSequence(*Set, Sequence) == nullptr)
    {
        return false;
    }
    FAnimationGraphStates::PlayOver(*State, Slot, Sequence, How);
    return true;
}

bool FAnimators::StopOver(MEntity Entity, FStringView Slot)
{
    FAnimationGraphStateComponent* const State = Entity.FindComponentToEdit<FAnimationGraphStateComponent>();
    const int32 Place = State != nullptr && State->Program.IsValid() ? FAnimationPrograms::FindSlot(*State->Program, Slot) : IndexNone;
    return Place != IndexNone && FAnimationGraphStates::StopOver(*State, Place);
}

FString FAnimators::GetOver(MEntity Entity, FStringView Slot)
{
    const FAnimationGraphStateComponent* const State = Entity.FindComponent<FAnimationGraphStateComponent>();
    const int32 Place = State != nullptr && State->Program.IsValid() ? FAnimationPrograms::FindSlot(*State->Program, Slot) : IndexNone;
    return Place != IndexNone ? State->Overs[Place].Sequence : FString();
}

FNamedValue* FAnimators::FindValue(MEntity Entity, FStringView Name, EValueKind Kind)
{
    FAnimationGraphStateComponent* const State = FAnimationGraphStates::FindOrMake(Entity);
    int32 Place = IndexNone;
    FNamedValue* const Value = State != nullptr ? FAnimationGraphStates::FindValue(*State, Name, Place) : nullptr;
    return Value != nullptr && Value->Kind == Kind ? Value : nullptr;
}

bool FAnimators::SetNumber(MEntity Entity, FStringView Name, float Value)
{
    FNamedValue* const Found = FindValue(Entity, Name, EValueKind::Number);
    if (Found != nullptr)
    {
        Found->Number.X = Value;
    }
    return Found != nullptr;
}

bool FAnimators::SetFlag(MEntity Entity, FStringView Name, bool bValue)
{
    FNamedValue* const Found = FindValue(Entity, Name, EValueKind::Flag);
    if (Found != nullptr)
    {
        Found->Number.X = bValue ? 1.0f : 0.0f;
    }
    return Found != nullptr;
}

bool FAnimators::SetText(MEntity Entity, FStringView Name, FStringView Value)
{
    FNamedValue* const Found = FindValue(Entity, Name, EValueKind::Text);
    if (Found != nullptr && Found->Text != Value)
    {
        Found->Text = FString(Value);
    }
    return Found != nullptr;
}

bool FAnimators::SetDirection(MEntity Entity, FStringView Name, FVector2 Value)
{
    FNamedValue* const Found = FindValue(Entity, Name, EValueKind::Direction);
    if (Found != nullptr)
    {
        Found->Number = Value;
    }
    return Found != nullptr;
}

bool FAnimators::SetPlace(MEntity Entity, FStringView Name, const FVector& Value)
{
    FNamedValue* const Found = FindValue(Entity, Name, EValueKind::Place);
    if (Found != nullptr)
    {
        Found->Place = Value;
    }
    return Found != nullptr;
}

TResult<void> FAnimators::SetValue(MEntity Entity, FStringView Name, FStringView Text)
{
    FAnimationGraphStateComponent* const State = FAnimationGraphStates::FindOrMake(Entity);
    if (State == nullptr)
    {
        return MakeError("'{}' has no Animator with a graph.", Entity.GetName());
    }
    int32 Place = IndexNone;
    FNamedValue* const Value = FAnimationGraphStates::FindValue(*State, Name, Place);
    if (Value == nullptr)
    {
        return MakeError("The graph of '{}' has no value called {}.", Entity.GetName(), Name);
    }
    ENGINE_RETURN_IF_ERROR(Value->Read(Text));
    FAnimationGraphStates::Hold(*State, Place);
    return {};
}

bool FAnimators::Fire(MEntity Entity, FStringView Name)
{
    FAnimationGraphStateComponent* const State = FAnimationGraphStates::FindOrMake(Entity);
    int32 Place = IndexNone;
    FNamedValue* const Value = State != nullptr ? FAnimationGraphStates::FindValue(*State, Name, Place) : nullptr;
    if (Value == nullptr || Value->Kind != EValueKind::Trigger)
    {
        return false;
    }
    Value->Number.X = 1.0f;
    FAnimationGraphStates::Hold(*State, Place);
    return true;
}

bool FAnimators::Go(MEntity Entity, FStringView State)
{
    FAnimationGraphStateComponent* const Graph = FAnimationGraphStates::FindOrMake(Entity);
    const int32 Place = Graph != nullptr ? FAnimationPrograms::FindState(*Graph->Program, State) : IndexNone;
    if (Place == IndexNone)
    {
        return false;
    }
    FAnimationGraphStates::Go(*Graph, Place);
    return true;
}

bool FAnimators::IsIn(MEntity Entity, FStringView State)
{
    return GetStates(Entity).Contains(FString(State));
}

TArray<FString> FAnimators::GetStates(MEntity Entity)
{
    const FAnimationGraphStateComponent* const State = Entity.FindComponent<FAnimationGraphStateComponent>();
    return State != nullptr && State->Program.IsValid() ? FAnimationGraphStates::GetStates(*State) : TArray<FString>();
}

TArray<FNamedValue> FAnimators::GetValues(MEntity Entity)
{
    const FAnimationGraphStateComponent* const State = Entity.FindComponent<FAnimationGraphStateComponent>();
    TArray<FNamedValue> Values;
    for (int32 Index = FAnimationGraphStateComponent::FirstValue; State != nullptr && Index < State->Values.Num(); ++Index)
    {
        Values.Add(State->Values[Index]);
    }
    return Values;
}

TArray<FString> FAnimators::Explain(MEntity Entity)
{
    const FAnimationGraphStateComponent* const State = Entity.FindComponent<FAnimationGraphStateComponent>();
    return State != nullptr && State->Program.IsValid() ? FAnimationGraphStates::Explain(*State, Entity) : TArray<FString>();
}

FAnimatorSave FAnimators::Save(MEntity Entity)
{
    const FAnimationGraphStateComponent* const State = Entity.FindComponent<FAnimationGraphStateComponent>();
    return State != nullptr && State->Program.IsValid() ? FAnimationGraphStates::Save(*State) : FAnimatorSave();
}

bool FAnimators::Restore(MEntity Entity, const FAnimatorSave& Saved)
{
    FAnimationGraphStateComponent* const State = FAnimationGraphStates::FindOrMake(Entity);
    if (State != nullptr)
    {
        FAnimationGraphStates::Restore(*State, Saved);
    }
    return State != nullptr;
}

void FAnimators::Face(MEntity Entity, FVector2 Facing)
{
    if (Facing.Length() > 0.0001f && Entity.HasComponent<FAnimatorComponent>())
    {
        (void)Entity.SetIfChanged(&FAnimatorComponent::Facing, Facing);
    }
}

void FAnimators::Dress(MEntity Entity, FStringView Layer, FAssetId Set)
{
    FAnimatorComponent* const Animator = Entity.FindComponentToEdit<FAnimatorComponent>();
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

FAnimatorNow FAnimators::GetNow(MEntity Entity, FStringView Layer)
{
    FAnimatorNow Now;
    const FAnimatorStateComponent* const State = Entity.FindComponent<FAnimatorStateComponent>();
    MAnimationSets* const Sets = State != nullptr ? Entity.GetWorld()->FindSubsystem<MAnimationSets>() : nullptr;
    if (const FAnimationSet* const Set = Sets != nullptr ? Sets->FindSet(State->Set) : nullptr)
    {
        const FAnimatorPlay& Shown = Layer.IsEmpty() ? State->Main : FAnimatorPlays::Find(*State, *Set, Layer);
        Now.Sequence = Shown.Play.Sequence;
        Now.Time = Shown.Play.Time;
        Now.Length = Shown.Length;
        Now.Rounds = Shown.Play.Rounds;
        Now.Direction = Shown.Direction;
        Now.bDone = Shown.Play.bDone;
    }
    return Now;
}

TArray<FAnimatorBox> FAnimators::FindBoxes(MEntity Entity, FStringView Name)
{
    TArray<FAnimatorBox> Boxes;
    const FAnimatorStateComponent* const State = Entity.FindComponent<FAnimatorStateComponent>();
    MAnimationSets* const Sets = State != nullptr ? Entity.GetWorld()->FindSubsystem<MAnimationSets>() : nullptr;
    const FAnimationSet* const Set = Sets != nullptr ? Sets->FindSet(State->Set) : nullptr;
    if (Set == nullptr)
    {
        return Boxes;
    }
    const FScenePlane Plane = FScenePlane::Of(*Entity.GetWorld());
    const FTransform Place = Entity.ComputeWorldTransform();
    const auto AddBoxes = [&Boxes, &Plane, &Place, Set, Name](const FAnimatorPlay& Shown)
    {
        const FAnimationSequence* const Sequence = FAnimationSets::FindSequence(*Set, Shown.Play.Sequence);
        for (const int32 Index : Shown.Play.Open)
        {
            const FBoxNotify* const Box = Sequence != nullptr && Sequence->Notifies.IsValidIndex(Index) ? Sequence->Notifies[Index].Value.Find<FBoxNotify>() : nullptr;
            if (Box != nullptr && (Name.IsEmpty() || Box->Name == Name))
            {
                FAnimatorBox& Added = Boxes.Emplace();
                Added.Name = Box->Name;
                Added.Angle = Plane.ToPlaneAngle(Place.Rotation);
                Added.Size = FVector2(Box->Size.X * FMath::Abs(Place.Scale.X), Box->Size.Y * FMath::Abs(Place.Scale.Y));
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

const FAnimationSet* FAnimators::FindStart(MEntity Entity, MSession& Session, FAnimatorStateComponent& Shown, FAnimationGraphStateComponent& State)
{
    MAnimationSets& Sets = Session.GetSubsystem<MAnimationSets>();
    const FAnimatorComponent& Animator = Entity.GetComponent<FAnimatorComponent>();
    const TSharedPtr<const FAnimationProgram> Program =
        Animator.Graph.IsValid() ? Session.GetSubsystem<MAnimationGraphs>().Find(Animator.Graph, Entity.GetWorld()->GetComponentTypes()) : nullptr;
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
    const FStaticMeshComponent* const Mesh = Set->Model.IsValid() ? Entity.FindComponent<FStaticMeshComponent>() : nullptr;
    FAnimationGraphStates::Begin(State, Program);
    State.Seed = Entity.GetId().GetTypeHash();
    State.Mesh = Mesh != nullptr ? Sets.FindModel(Mesh->Mesh) : nullptr;
    FAnimationNotifyRun Where;
    Where.Entity = Entity;
    TArray<FNotifyCall> Calls;
    TArray<FAnimatorTold> Told;
    MAnimationRun(State, *Set, Sets, Where, 0, Calls, Told).Step(0.0f);
    FAnimatorPlays::Take(Shown, State, *Set, Animator.Facing);
    return Set;
}

TSharedPtr<const FMeshPose> FAnimators::PoseAt(MEntity Entity, float Seconds, MSession& Session)
{
    MAnimationSets& Sets = Session.GetSubsystem<MAnimationSets>();
    const FAnimatorComponent* const Animator = Entity.FindComponent<FAnimatorComponent>();
    const FStaticMeshComponent* const Mesh = Entity.FindComponent<FStaticMeshComponent>();
    const TSharedPtr<const FMeshData> Data = Animator != nullptr && Mesh != nullptr ? Sets.FindModel(Mesh->Mesh) : nullptr;
    if (!Data.IsValid())
    {
        return nullptr;
    }
    FAnimatorStateComponent Shown;
    FAnimationGraphStateComponent State;
    const FAnimationSet* const Set = FindStart(Entity, Session, Shown, State);
    if (Set == nullptr || !Set->Model.IsValid() || !Sets.IsReady(*Set))
    {
        return nullptr;
    }
    TArray<FPoseStep> Steps;
    if (State.Steps.IsValidIndex(State.Shown.Pose))
    {
        (void)FPoseSteps::Copy(State.Steps, State.Shown.Pose, Steps);
    }
    else if (const FAnimationSequence* const Sequence = FAnimatorPlays::FindSequence(*Set, Shown.Main))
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
    FPoseSteps::Move(Steps, Animator->bPlaying ? Seconds * Animator->Speed : 0.0f);
    return FPoseSteps::MakePose(Steps, Steps.Num() - 1, Data);
}

bool FAnimators::ShowAt(MEntity Entity, float Seconds, MSession& Session, FSpriteComponent& Sprite)
{
    MAnimationSets& Sets = Session.GetSubsystem<MAnimationSets>();

    // Its own Animator, or that of its parent for a layer
    const FAnimationLayerComponent* const Own = Entity.FindComponent<FAnimationLayerComponent>();
    const bool bPart = Own != nullptr && !Entity.HasComponent<FAnimatorComponent>() && Entity.GetParent().IsValid();
    const MEntity Holder = bPart ? Entity.GetParent() : Entity;
    const FAnimatorComponent* const Animator = Holder.FindComponent<FAnimatorComponent>();
    if (Animator == nullptr)
    {
        return false;
    }
    const FStringView Layer = Own != nullptr ? FStringView(Own->Layer) : FStringView();
    FAnimatorStateComponent Shown;
    FAnimationGraphStateComponent State;
    const FAnimationSet* const Set = FindStart(Holder, Session, Shown, State);
    if (Set == nullptr || Set->Model.IsValid())
    {
        return false;
    }
    FAnimatorPlay Play = FAnimatorPlays::Find(Shown, *Set, Layer);
    const FAnimationSequence* const Sequence = FAnimatorPlays::FindSequence(*Set, Play);
    if (Sequence == nullptr)
    {
        return false;
    }

    // One that plays nothing yet stands in the first picture of its set
    const bool bStands = State.Program.IsValid() && Play.Play.Sequence.IsEmpty();
    if (!State.Program.IsValid() || bStands)
    {
        Play.Play.bLoop = Sequence->bLoop;
        FAnimatorPlays::Turn(Play, *Sequence, Animator->Facing);
    }
    const float Speed = Animator->bPlaying && !bStands ? Animator->Speed * Play.Speed : 0.0f;
    const float Length = Sets.GetLength(*Set, *Sequence);
    const float Rounds = Length > 0.0f ? Seconds * Speed / Length : 0.0f;
    const float Share = Play.Play.bLoop ? Rounds - FMath::Floor(Rounds) : FMath::Clamp(Rounds, 0.0f, 1.0f);
    const FSequencePicture* const Picture = MAnimators::ShowLayer(*Animator, *Set, *Sequence, Layer, Play.Direction, Share, Sets, Sprite);

    if (bPart)
    {
        Sprite.bWithParent = true;
        Sprite.DrawOrder = FAnimationSets::GetPart(*Set, Layer, Picture);
    }
    return true;
}

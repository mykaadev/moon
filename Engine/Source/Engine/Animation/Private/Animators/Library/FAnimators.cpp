#include "Animators/Library/FAnimators.h"

#include "AnimationGraphs/Library/FAnimationGraphStates.h"
#include "AnimationGraphs/Library/FAnimationPrograms.h"
#include "AnimationGraphs/MAnimationGraphs.h"
#include "AnimationGraphs/MAnimationRun.h"
#include "AnimationSets/AnimationNotifies.h"
#include "AnimationSets/Library/FAnimationSets.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/MAnimators.h"
#include "Components/Data/Components.h"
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

FAnimatorNow FAnimators::GetNow(MEntity Entity)
{
    FAnimatorNow Now;
    if (const FAnimatorStateComponent* const State = Entity.FindComponent<FAnimatorStateComponent>())
    {
        Now.Sequence = State->Play.Sequence;
        Now.Time = State->Play.Time;
        Now.Length = State->Length;
        Now.Rounds = State->Play.Rounds;
        Now.Direction = State->Direction;
        Now.bDone = State->Play.bDone;
    }
    return Now;
}

TArray<FAnimatorBox> FAnimators::FindBoxes(MEntity Entity, FStringView Name)
{
    TArray<FAnimatorBox> Boxes;
    const FAnimatorStateComponent* const State = Entity.FindComponent<FAnimatorStateComponent>();
    MAnimationSets* const Sets = State != nullptr ? Entity.GetWorld()->FindSubsystem<MAnimationSets>() : nullptr;
    const FAnimationSet* const Set = Sets != nullptr ? Sets->FindSet(State->Set) : nullptr;
    const FAnimationSequence* const Sequence = Set != nullptr ? FAnimationSets::FindSequence(*Set, State->Play.Sequence) : nullptr;
    if (Sequence == nullptr)
    {
        return Boxes;
    }
    const FScenePlane Plane = FScenePlane::Of(*Entity.GetWorld());
    const FTransform Place = Entity.ComputeWorldTransform();
    for (const int32 Index : State->Play.Open)
    {
        const FBoxNotify* const Box = Sequence->Notifies.IsValidIndex(Index) ? Sequence->Notifies[Index].Value.Find<FBoxNotify>() : nullptr;
        if (Box != nullptr && (Name.IsEmpty() || Box->Name == Name))
        {
            FAnimatorBox& Added = Boxes.Emplace();
            Added.Name = Box->Name;
            Added.Angle = Plane.ToPlaneAngle(Place.Rotation);
            Added.Size = FVector2(Box->Size.X * FMath::Abs(Place.Scale.X), Box->Size.Y * FMath::Abs(Place.Scale.Y));
            const FVector2 Away = FVector2(Box->Middle.X * Place.Scale.X * (State->bMirror ? -1.0f : 1.0f), Box->Middle.Y * Place.Scale.Y);
            Added.Middle = Plane.ToPlane(Place.Location) + Away.Rotated(Added.Angle);
        }
    }
    return Boxes;
}

bool FAnimators::ShowAt(MEntity Entity, float Seconds, MSession& Session, FSpriteComponent& Sprite)
{
    MAnimationSets& Sets = Session.GetSubsystem<MAnimationSets>();

    // Its own Animator, or that of its parent for a layer
    const FAnimationLayerComponent* const Layer = Entity.FindComponent<FAnimationLayerComponent>();
    const FAnimatorComponent* Animator = Entity.FindComponent<FAnimatorComponent>();
    if (Animator == nullptr && Layer != nullptr && Entity.GetParent().IsValid())
    {
        Animator = Entity.GetParent().FindComponent<FAnimatorComponent>();
    }
    if (Animator == nullptr)
    {
        return false;
    }
    FAssetId SetId = Animator->Set;
    FString Name = Animator->Sequence;
    FVector2 Facing = Animator->Facing;
    float Speed = Animator->bPlaying ? Animator->Speed : 0.0f;
    TOptional<bool> Loops;
    if (Animator->Graph.IsValid())
    {
        // The graph as it is at its start says what plays
        const TSharedPtr<const FAnimationProgram> Program = Session.GetSubsystem<MAnimationGraphs>().Find(Animator->Graph, Entity.GetWorld()->GetComponentTypes());
        SetId = Program.IsValid() && !SetId.IsValid() ? Program->Source.Set : SetId;
        const FAnimationSet* const Whole = Program.IsValid() ? Sets.FindSet(SetId) : nullptr;
        if (Whole == nullptr)
        {
            return false;
        }
        FAnimationGraphStateComponent State;
        FAnimationGraphStates::Begin(State, Program);
        FAnimationNotifyRun Where;
        Where.Entity = Entity;
        TArray<FNotifyCall> Calls;
        TArray<FAnimatorTold> Told;
        MAnimationRun(State, *Whole, Sets, Where, 0, Calls, Told).Step(0.0f);
        const FAnimationMemory* const Shown = State.Shown.Play != IndexNone ? &State.Memories[State.Shown.Play] : nullptr;
        const bool bPlays = Shown != nullptr && Shown->bPlays;

        // One that plays nothing yet stands in the first picture of its set
        Name = bPlays ? Shown->Play.Sequence : FString();
        Facing = State.Shown.Facing.IsSet() ? *State.Shown.Facing : Facing;
        Speed = bPlays ? Speed * Shown->Speed : 0.0f;
        Loops = bPlays ? TOptional<bool>(Shown->Play.bLoop) : TOptional<bool>();
    }
    const FAnimationSet* const Set = Sets.FindSet(SetId);
    const FAnimationSequence* const Sequence = Set == nullptr || Set->Sequences.IsEmpty() ? nullptr
        : Name.IsEmpty()                                                                  ? &Set->Sequences[0]
                                                                                          : FAnimationSets::FindSequence(*Set, Name);
    if (Sequence == nullptr)
    {
        return false;
    }
    const float Length = Sets.GetLength(*Sequence);
    const float Rounds = Length > 0.0f ? Seconds * Speed / Length : 0.0f;
    const float Share = (Loops.IsSet() ? *Loops : Sequence->bLoop) ? Rounds - FMath::Floor(Rounds) : FMath::Clamp(Rounds, 0.0f, 1.0f);
    const int32 Direction = FAnimationSets::FindDirection(*Sequence, Facing, 0);
    const FSequencePicture* const Picture = MAnimators::ShowLayer(*Animator, *Set, *Sequence, Layer != nullptr ? FStringView(Layer->Layer) : FStringView(), Direction, Share, Sets, Sprite);

    // A layer lies over those before it, counted from the sprite of the Animator
    const FSpriteComponent* const Root = Layer != nullptr ? Entity.GetParent().FindComponent<FSpriteComponent>() : nullptr;
    const int32 Place = Layer != nullptr ? Set->Layers.IndexOfByPredicate([Layer](const FString& Name) { return Name == Layer->Layer; }) : 0;
    Sprite.DrawOrder = (Root != nullptr ? Root->DrawOrder : Sprite.DrawOrder) + FMath::Max(Place, 0) + (Picture != nullptr ? Picture->Order : 0);
    return true;
}

#include "Animators/Library/FAnimators.h"

#include "AnimationSets/AnimationNotifies.h"
#include "AnimationSets/Library/FAnimationSets.h"
#include "AnimationSets/MAnimationSets.h"
#include "Animators/Components/AnimatorComponents.h"
#include "Animators/MAnimators.h"
#include "Components/Data/Components.h"
#include "World/FScenePlane.h"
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

bool FAnimators::ShowAt(MEntity Entity, float Seconds, MAnimationSets& Sets, FSpriteComponent& Sprite)
{
    // Its own Animator, or that of its parent for a layer
    const FAnimationLayerComponent* const Layer = Entity.FindComponent<FAnimationLayerComponent>();
    const FAnimatorComponent* Animator = Entity.FindComponent<FAnimatorComponent>();
    if (Animator == nullptr && Layer != nullptr && Entity.GetParent().IsValid())
    {
        Animator = Entity.GetParent().FindComponent<FAnimatorComponent>();
    }
    const FAnimationSet* const Set = Animator != nullptr ? Sets.FindSet(Animator->Set) : nullptr;
    const FAnimationSequence* const Sequence = Set == nullptr || Set->Sequences.IsEmpty() ? nullptr
        : Animator->Sequence.IsEmpty()                                                    ? &Set->Sequences[0]
                                                                                          : FAnimationSets::FindSequence(*Set, Animator->Sequence);
    if (Sequence == nullptr)
    {
        return false;
    }
    const float Length = Sets.GetLength(*Sequence);
    const float Rounds = Length > 0.0f && Animator->bPlaying ? Seconds * Animator->Speed / Length : 0.0f;
    const float Share = Sequence->bLoop ? Rounds - FMath::Floor(Rounds) : FMath::Clamp(Rounds, 0.0f, 1.0f);
    const int32 Direction = FAnimationSets::FindDirection(*Sequence, Animator->Facing, 0);
    const FSequencePicture* const Picture = MAnimators::ShowLayer(*Animator, *Set, *Sequence, Layer != nullptr ? FStringView(Layer->Layer) : FStringView(), Direction, Share, Sets, Sprite);

    // A layer lies over those before it, counted from the sprite of the Animator
    const FSpriteComponent* const Root = Layer != nullptr ? Entity.GetParent().FindComponent<FSpriteComponent>() : nullptr;
    const int32 Place = Layer != nullptr ? Set->Layers.IndexOfByPredicate([Layer](const FString& Name) { return Name == Layer->Layer; }) : 0;
    Sprite.DrawOrder = (Root != nullptr ? Root->DrawOrder : Sprite.DrawOrder) + FMath::Max(Place, 0) + (Picture != nullptr ? Picture->Order : 0);
    return true;
}

#include "Animation/Animators/Libraries/LAnimatorPlaysLibrary.h"

#include "Animation/AnimationGraphs/Components/CAnimationGraphStateComponent.h"
#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"
#include "Animation/Animators/Components/CAnimatorStateComponent.h"

const FAnimatorPlay& LAnimatorPlaysLibrary::Find(const CAnimatorStateComponent& State, const FAnimationSet& Set, FStringView Layer)
{
    const FStringView Key = LAnimationSetsLibrary::GetLayerKey(Set, Layer);
    const FAnimatorPlay* const Own = State.Layers.FindByPredicate([&Set, Key](const FAnimatorPlay& Each) { return LAnimationSetsLibrary::GetLayerKey(Set, Each.Layer) == Key; });
    return Own != nullptr ? *Own : State.Main;
}

const FAnimationSequence* LAnimatorPlaysLibrary::FindSequence(const FAnimationSet& Set, const FAnimatorPlay& Play)
{
    const bool bNothing = Play.Play.Sequence.IsEmpty() && !Set.Sequences.IsEmpty();
    return bNothing ? &Set.Sequences[0] : LAnimationSetsLibrary::FindSequence(Set, Play.Play.Sequence);
}

float LAnimatorPlaysLibrary::GetShare(const FAnimatorPlay& Play)
{
    return Play.Length > 0.0f ? LMathLibrary::Clamp(Play.Play.Time / Play.Length, 0.0f, 1.0f) : 0.0f;
}

void LAnimatorPlaysLibrary::Turn(FAnimatorPlay& Play, const FAnimationSequence& Sequence, FVector2 Facing)
{
    Play.Direction = LAnimationSetsLibrary::FindDirection(Sequence, Facing, Play.Direction);
    const FSequencePicture* const Main = LAnimationSetsLibrary::FindPicture(Sequence, {}, Play.Direction);
    Play.bMirror = Main != nullptr && Main->bMirror;
}

void LAnimatorPlaysLibrary::Take(CAnimatorStateComponent& State, const CAnimationGraphStateComponent& Graph, const FAnimationSet& Set, FVector2 Facing)
{
    const FAnimationOutput& Shown = Graph.Shown;
    const FVector2 Whole = Shown.Facing.Get(Facing);
    TakeOne(State.Main, Graph, Shown.Play, Set, Whole);
    State.Layers.RemoveAll([&Shown](const FAnimatorPlay& Each) { return Shown.FindLayer(Each.Layer) == nullptr; });
    for (const FAnimationLayerOutput& Layer : Shown.Layers)
    {
        // One that shows the same as the rest needs nothing of its own
        const bool bSame = Layer.Play == Shown.Play && !Layer.Facing.IsSet();
        const int32 Place = State.Layers.IndexOfByPredicate([&Layer](const FAnimatorPlay& Each) { return Each.Layer == Layer.Layer; });
        if (bSame && Place != IndexNone)
        {
            State.Layers.RemoveAt(Place);
        }
        if (bSame)
        {
            continue;
        }
        if (Place == IndexNone)
        {
            FAnimatorPlay& Added = State.Layers.Emplace();
            Added.Layer = Layer.Layer;
            Added.Direction = State.Main.Direction;
        }
        TakeOne(Place != IndexNone ? State.Layers[Place] : State.Layers.Last(), Graph, Layer.Play, Set, Layer.Facing.Get(Whole));
    }
}

void LAnimatorPlaysLibrary::TakeOne(FAnimatorPlay& Play, const CAnimationGraphStateComponent& Graph, int32 Place, const FAnimationSet& Set, FVector2 Facing)
{
    if (const FAnimationMemory* const Memory = Place != IndexNone ? &Graph.Memories[Place] : nullptr; Memory != nullptr && Memory->bPlays)
    {
        Play.Play = Memory->Play;
        Play.Length = Memory->Length;
        Play.Speed = Memory->Speed;
        Play.From = Place;
    }
    if (const FAnimationSequence* const Sequence = LAnimationSetsLibrary::FindSequence(Set, Play.Play.Sequence))
    {
        Turn(Play, *Sequence, Facing);
    }
}

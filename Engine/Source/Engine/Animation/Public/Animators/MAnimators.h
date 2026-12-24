#pragma once

#include "Animators/Data/FAnimatorTold.h"
#include "Animators/Data/FNotifyCall.h"
#include "CoreMinimal.h"
#include "World/MSubsystem.h"

// Moves the Animators of a world on in each fixed step, and shows them on their sprites
class MAnimators final : public MSubsystem
{
public: // Functions
    /** Registers the subsystem with Types, which worlds make with their first Animator */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Finds the session's animation sets */
    void Initialize(class MSession& Session) override;

    /** Shows the first pictures, before anything is drawn */
    void OnStart(class MWorld& World) override;

    /** Moves each Animator on, shows it, then runs what happened on the way */
    void OnFixedUpdate(MWorld& World, float FixedDeltaTime) override;

    /** Changes Sprite to the picture of Sequence for Layer at Share of its round, from the skins of Animator or from Set. Gives the picture, or null when the layer has none */
    static const struct FSequencePicture* ShowLayer(const struct FAnimatorComponent& Animator, const struct FAnimationSet& Set, const struct FAnimationSequence& Sequence,
        FStringView Layer, int32 Direction, float Share, class MAnimationSets& Sets, struct FSpriteComponent& Sprite);

private: // Functions
    /** Moves the Animator of Entity on by DeltaTime and shows it */
    void Step(MEntity Entity, const FAnimatorComponent& Animator, float DeltaTime);

    /** Moves the sequence that Animator names on by DeltaTime. The set that it plays, or null for nothing to show */
    const FAnimationSet* StepSequence(MEntity Entity, const FAnimatorComponent& Animator, struct FAnimatorStateComponent& State, float DeltaTime);

    /** Moves the blueprint of Animator on by DeltaTime. The set that it plays, or null for nothing to show */
    const FAnimationSet* StepBlueprint(MEntity Entity, const FAnimatorComponent& Animator, FAnimatorStateComponent& State, float DeltaTime);

    /** Turns State, which plays Sequence, to Facing */
    void Turn(FAnimatorStateComponent& State, const FAnimationSequence& Sequence, FVector2 Facing) const;

    /** Runs the waiting calls and events */
    void Tell(MWorld& World, float DeltaTime);

    /** Changes the sprite of Entity, when it has one, to its picture */
    const FSequencePicture* Show(MEntity Entity, const FAnimatorComponent& Animator, const FAnimationSet& Set, const FAnimationSequence& Sequence, FStringView Layer,
        int32 Direction, float Share, int32 BaseOrder) const;

private: // Variables
    /** Where the sets are read from; null when the session has none */
    MAnimationSets* Sets = nullptr;

    /** What the notifies of this step do, kept to reuse its memory */
    TArray<FNotifyCall> Calls;

    /** What the Animators tell in this step, kept to reuse its memory */
    TArray<FAnimatorTold> Told;
};

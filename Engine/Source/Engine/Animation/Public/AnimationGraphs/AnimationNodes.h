#pragma once

#include "AnimationGraphs/FAnimationNode.h"
#include "Conditions/FCondition.h"

// The nodes that come with the engine

// Whether a sequence starts again at its end
enum class EAnimationLoop : uint8
{
    AsTheSequence, // as the set says
    Loop,
    Once,
};

// What a level gives: the character shows it, or the state that the level lies in
struct MSTRUCT(DisplayName("Result"), Tooltip("What the character shows. Each state has its own")) FResultNode final : public FAnimationNode
{
    void Describe(FGraphNodeDesc& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;
};

// Plays a sequence of the set
struct MSTRUCT(DisplayName("Play"), Tooltip("Plays a sequence of the animation set")) FPlayNode final : public FAnimationNode
{
    MPROPERTY(EditAnywhere, Options("AnimationGraphSequences"))
    FString Sequence;

    MPROPERTY(EditAnywhere, Tooltip("2 plays twice as fast, and a negative number plays backwards"))
    float Speed = 1.0f;

    /** A value that the speed is multiplied with */
    MPROPERTY(EditAnywhere, DisplayName("Speed Value"), Options("AnimationGraphNumbers"), Tooltip("A value of the graph that the speed is multiplied with. Empty for none"))
    FString SpeedValue;

    MPROPERTY(EditAnywhere)
    EAnimationLoop Loop = EAnimationLoop::AsTheSequence;

    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"), Tooltip("Where in the sequence it starts"))
    float Start = 0.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void AddValueNames(TArray<FString>& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;
};

// Turns the character
struct MSTRUCT(DisplayName("Set Direction"), Tooltip("Turns the character to where a value points")) FSetDirectionNode final : public FAnimationNode
{
    /** The value with the direction. While it has no length, the character looks where it did */
    MPROPERTY(EditAnywhere, Options("AnimationGraphDirections"), Tooltip("A direction of the graph. While it is 0, 0 the character looks where it did"))
    FString Direction;

    void Describe(FGraphNodeDesc& Out) const override;
    void AddValueNames(TArray<FString>& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;
};

// Is in one of its states at a time, and shows what that state gives
struct MSTRUCT(DisplayName("State Machine"), Tooltip("Shows one of its states, and arrows between them say when it changes")) FStateMachineNode final : public FAnimationNode
{
    MPROPERTY(EditAnywhere)
    FString Name;

    void Describe(FGraphNodeDesc& Out) const override;
    void Begin(FGraphStart& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;
    [[nodiscard]] TOptional<EAnimationLevel> GetInside() const override { return EAnimationLevel::States; }
};

// Where a state machine starts
struct MSTRUCT(DisplayName("Entry"), Tooltip("Where the machine starts. With several arrows, the first one whose rules hold")) FEntryNode final : public FAnimationNode
{
    void Describe(FGraphNodeDesc& Out) const override;
    [[nodiscard]] EAnimationLevel GetLevel() const override { return EAnimationLevel::States; }
};

// Its arrows can be taken in every state
struct MSTRUCT(DisplayName("Any State"), Tooltip("Its arrows can be taken in every state, such as one to Hurt")) FAnyStateNode final : public FAnimationNode
{
    void Describe(FGraphNodeDesc& Out) const override;
    [[nodiscard]] EAnimationLevel GetLevel() const override { return EAnimationLevel::States; }
};

// A state of a machine, such as Walk. What it shows lies in it
struct MSTRUCT(DisplayName("State"), Tooltip("What the character does for a while, such as Walk")) FStateNode final : public FAnimationNode
{
    MPROPERTY(EditAnywhere)
    FString Name;

    void Describe(FGraphNodeDesc& Out) const override;
    void Begin(FGraphStart& Out) const override;
    [[nodiscard]] EAnimationLevel GetLevel() const override { return EAnimationLevel::States; }
    [[nodiscard]] TOptional<EAnimationLevel> GetInside() const override { return EAnimationLevel::Graph; }
};

// Joins arrows: what they have in common is said once. The machine never stays in it
struct MSTRUCT(DisplayName("Conduit"), Tooltip("Joins arrows, so that rules they share are said once. The machine never stays in it")) FConduitNode final : public FAnimationNode
{
    MPROPERTY(EditAnywhere)
    FString Name;

    MPROPERTY(EditAnywhere, Tooltip("What must hold to pass through it, besides the rules of the arrows"))
    TArray<TAnyOf<FCondition>> Rules;

    void Describe(FGraphNodeDesc& Out) const override;
    void AddValueNames(TArray<FString>& Out) const override;
    [[nodiscard]] EAnimationLevel GetLevel() const override { return EAnimationLevel::States; }
};

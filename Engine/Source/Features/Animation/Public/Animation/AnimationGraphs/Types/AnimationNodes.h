#pragma once

#include "Animation/AnimationGraphs/Types/EAnimationLoop.h"
#include "Animation/AnimationGraphs/Types/FAnimationNode.h"
#include "Conditions/Types/FCondition.h"

// The nodes that come with the engine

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
    void AddSequenceNames(TArray<FString>& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;
};

// Turns the character
struct MSTRUCT(DisplayName("Set Direction"), Tooltip("Turns the character to where a value points")) FSetDirectionNode final : public FAnimationNode
{
    /** The value with the direction. While it has no length, the character looks where it did */
    MPROPERTY(EditAnywhere, Options("AnimationGraphDirections"), Tooltip("A direction of the graph. While it is 0, 0 the character looks where it did"))
    FString Direction;

    [[nodiscard]] EAnimationArt GetArt() const override { return EAnimationArt::Pictures; }
    void Describe(FGraphNodeDesc& Out) const override;
    void AddValueNames(TArray<FString>& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;
};

// One of the inputs of a Random node
struct MSTRUCT(DisplayName("Choice")) FRandomChoice final
{
    /** The name of its pin */
    MPROPERTY(AutoId)
    FString Id;

    MPROPERTY(EditAnywhere, ClampMin(0), Tooltip("How often it is chosen beside the others: 2 is twice as often as 1"))
    float Weight = 1.0f;
};

// Shows one of its inputs, and chooses again after each round of it
struct MSTRUCT(DisplayName("Random"), Tooltip("Shows one of its inputs, and chooses again each time that its sequence is over")) FRandomNode final : public FAnimationNode
{
public: // Functions
    /** A node with two choices */
    FRandomNode();

    void Describe(FGraphNodeDesc& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;

public: // Variables
    MPROPERTY(EditAnywhere)
    TArray<FRandomChoice> Choices;

    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"), Tooltip("How long the change to another input takes, for a character with a model"))
    float Blend = 0.2f;

private: // Functions
    /** A choice that something is linked to, by its place; IndexNone when there is none */
    [[nodiscard]] int32 Choose(MAnimationRun& Run) const;
};

// One of the inputs of a Select node
struct MSTRUCT(DisplayName("Choice")) FSelectChoice final
{
    /** The name of its pin */
    MPROPERTY(AutoId)
    FString Id;

    MPROPERTY(EditAnywhere, Tooltip("When it shows: all of these hold"))
    TArray<TAnyOf<FCondition>> Rules;
};

// What an input does while another one shows
enum class ESelectOthers : uint8
{
    StartAnew, // when they show again
    GoOn,      // unseen, without their notifies
    Wait,      // where they are
};

// Shows the first of its inputs whose rules hold
struct MSTRUCT(DisplayName("Select"), Tooltip("Shows the first input whose rules hold, such as another walk while a weapon is out")) FSelectNode final : public FAnimationNode
{
public: // Functions
    /** A node with one choice */
    FSelectNode();

    void Describe(FGraphNodeDesc& Out) const override;
    void AddValueNames(TArray<FString>& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;

public: // Variables
    MPROPERTY(EditAnywhere)
    TArray<FSelectChoice> Choices;

    MPROPERTY(EditAnywhere, Tooltip("What the inputs that do not show do: they start anew when they show again, go on unseen, or wait where they are"))
    ESelectOthers Others = ESelectOthers::StartAnew;

    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"), Tooltip("How long the change to another input takes, for a character with a model"))
    float Blend = 0.2f;
};

// Where code can play a sequence over what is linked to it
struct MSTRUCT(DisplayName("Slot"), Tooltip("Shows what is linked to it, until code plays a sequence over it, such as an attack")) FSlotNode final : public FAnimationNode
{
    MPROPERTY(EditAnywhere, Tooltip("What code calls it. Only needed when there are several, such as Arms"))
    FString Name;

    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"), Tooltip("How long what plays over it takes to come and to go, for a character with a model"))
    float Blend = 0.15f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;
    [[nodiscard]] FStringView GetName() const override { return Name; }
};

// One of the layers that a Layers node gives something of its own
struct MSTRUCT(DisplayName("Layer")) FLayersChoice final
{
    /** The name of its pin */
    MPROPERTY(AutoId)
    FString Id;

    MPROPERTY(EditAnywhere, Options("AnimationGraphLayers"), Tooltip("The layer of the set, such as Arms"))
    FString Layer;
};

// Puts a character together from layers that show different things
struct MSTRUCT(DisplayName("Layers"), Tooltip("Gives layers of the character something of their own, such as arms that attack while the legs walk")) FLayersNode final : public FAnimationNode
{
public: // Functions
    /** A node with one layer to pick */
    FLayersNode();

    [[nodiscard]] EAnimationArt GetArt() const override { return EAnimationArt::Pictures; }
    void Describe(FGraphNodeDesc& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;

public: // Variables
    MPROPERTY(EditAnywhere)
    TArray<FLayersChoice> Layers;
};

// Gives what a node on a level above gives
struct MSTRUCT(DisplayName("Use Result"), Tooltip("Gives what a state machine or a slot on a level above gives, such as the legs in the state Attack")) FUseResultNode final : public FAnimationNode
{
    MPROPERTY(EditAnywhere, DisplayName("Of"), Options("AnimationGraphResults"), Tooltip("The name of a state machine or a slot on a level above"))
    FString Of;

    void Describe(FGraphNodeDesc& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;

    /** The input that the program links to what it names. The node shows no pin for it */
    static constexpr FStringView Input = FStringView("Result");
};

// Is in one of its states at a time, and shows what that state gives
struct MSTRUCT(DisplayName("State Machine"), Tooltip("Shows one of its states, and arrows between them say when it changes")) FStateMachineNode final : public FAnimationNode
{
    MPROPERTY(EditAnywhere)
    FString Name;

    void Describe(FGraphNodeDesc& Out) const override;
    void Begin(FGraphStart& Out) const override;
    void Run(MAnimationRun& Run, FAnimationOutput& Out) const override;
    [[nodiscard]] FStringView GetName() const override { return Name; }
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
    [[nodiscard]] FStringView GetName() const override { return Name; }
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
    [[nodiscard]] FStringView GetName() const override { return Name; }
    [[nodiscard]] EAnimationLevel GetLevel() const override { return EAnimationLevel::States; }
};

#pragma once

#include "Animation/AnimationGraphs/Types/FAnimationNode.h"
#include "Assets/Types/FAssetId.h"
#include "Conditions/Types/FCondition.h"
#include "Conditions/Types/FNamedValue.h"

// A value that the rules and the nodes of a graph look at, such as Speed
struct MSTRUCT(DisplayName("Value")) FAnimationValue final
{
    MPROPERTY(EditAnywhere)
    FString Name;

    MPROPERTY(EditAnywhere)
    EValueKind Kind = EValueKind::Number;

    MPROPERTY(EditAnywhere, Tooltip("What it is at first. Empty for 0, false or nothing"))
    FString Start;

    /** The property that it follows, on the entity or on the nearest one above it that has it */
    MPROPERTY(EditAnywhere, DisplayName("Follows"), Options("AnimationGraphFollows"),
        Tooltip("The property that it follows, on the character or on what it is a part of. A number that follows a velocity is its length. Empty for a value that code sets"))
    FString From;

    /** How long a trigger waits for an arrow */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"), Tooltip("Only for a trigger: how long it waits for an arrow that uses it"))
    float Hold = 0.2f;
};

// A node of a graph in a file
struct FAnimationGraphNode final : public FGraphNode
{
    MPROPERTY(EditAnywhere)
    TAnyOf<FAnimationNode> Value;
};

// A link of a graph. Between states it is an arrow, which says when the machine changes
struct MSTRUCT(DisplayName("Arrow")) FAnimationArrow final : public FGraphLink
{
    /** All of them must hold */
    MPROPERTY(EditAnywhere, Tooltip("When the arrow is taken: all of these hold"))
    TArray<TAnyOf<FCondition>> Rules;

    /** True to wait until the round of the state's sequence is over */
    MPROPERTY(EditAnywhere, DisplayName("At the End"), Tooltip("Waits until the sequence of the state is over, or its round for one that starts again"))
    bool bAtEnd = false;

    /** The highest one is taken when several arrows can be */
    MPROPERTY(EditAnywhere, Tooltip("When several arrows can be taken, the one with the highest number is"))
    int32 Priority = 0;

    /** The sequence that plays once before the state that it leads to */
    MPROPERTY(EditAnywhere, Options("AnimationGraphSequences"), Tooltip("A sequence that plays once before the next state, such as Land. Empty for none"))
    FString Between;

    /** How long the state that it leads to takes to replace the old one */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"), Tooltip("How long the change takes, for a character with a model. With At the End it begins that much before the end"))
    float Blend = 0.2f;

    /** Says when it is taken, on its line in the graph */
    void Describe(FGraphLinkDesc& Out) const;

    /** For an arrow of Any State: true to start the state again while the machine is in it */
    MPROPERTY(EditAnywhere, DisplayName("May Restart"), Tooltip("Only for an arrow from Any State: starts the state again while the character is in it"))
    bool bMayRestart = false;
};

// Decides what a character plays, by its state and by values such as its speed
struct MSTRUCT(DisplayName("Animation Graph"), Tooltip("What a character plays, and when")) FAnimationGraph final
{
public: // Functions
    /** A graph that shows what a state machine gives, with a slot to play over it and a direction, for a new file */
    [[nodiscard]] static FAnimationGraph MakeNew();

    /** Why no link can go from From to To */
    [[nodiscard]] static TResult<void> CanLink(const FAnimationNode& From, const FAnimationNode& To);

    /** Why Node cannot lie in Holder, which is null for the top of the graph */
    [[nodiscard]] static TResult<void> CanAdd(const FAnimationNode& Node, const FAnimationNode* Holder);

    /** The names of its values */
    void AddValueNames(TArray<FString>& Out) const;

    /** Finds levels without a result, states that nothing leads to, and names that nothing has */
    void Check(TArray<FGraphProblem>& Out) const;

public: // Variables
    /** What it plays for an Animator without a set of its own */
    MPROPERTY(EditAnywhere, AssetType("AnimationSet"), Tooltip("The set whose sequences it plays. An Animator with a set of its own plays that one"))
    FAssetId Set;

    MPROPERTY(EditAnywhere)
    TArray<FAnimationValue> Values;

    MPROPERTY()
    TArray<FAnimationGraphNode> Nodes;

    MPROPERTY()
    TArray<FAnimationArrow> Links;

    MPROPERTY()
    TArray<FGraphComment> Comments;

    MPROPERTY()
    TArray<FGraphGroup> Groups;
};

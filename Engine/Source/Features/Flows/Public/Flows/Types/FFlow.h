#pragma once

#include "Conditions/Types/FNamedValue.h"
#include "Flows/Types/FFlowStep.h"

// A value that a flow keeps while it runs, such as Coins
struct MSTRUCT(DisplayName("Value")) FFlowValue final
{
    MPROPERTY(EditAnywhere)
    FString Name;

    MPROPERTY(EditAnywhere)
    EValueKind Kind = EValueKind::Number;

    MPROPERTY(EditAnywhere, Tooltip("What it is at first. Empty for 0, false or nothing"))
    FString Start;
};

// A node of a flow in a file
struct FFlowNode final : public FGraphNode
{
    MPROPERTY(EditAnywhere)
    TAnyOf<FFlowStep> Value;
};

// Steps that run one after the other while the game does, such as those of a door, a cutscene or a quest.
// Derive your own type of flow from it, such as a dialogue, and register it with LFlowsLibrary
struct MSTRUCT(DisplayName("Flow"), Tooltip("steps that run one after the other, such as those of a door or a quest")) FFlow
{
public: // Functions
    /** A flow with its first step, for a new file */
    [[nodiscard]] static FFlow MakeNew();

    /** Adds the names of its values to Out */
    void AddValueNames(TArray<FString>& Out) const;

    /** Finds a missing start, steps that nothing leads to, and names that nothing has */
    void Check(TArray<FGraphProblem>& Out) const;

public: // Variables
    MPROPERTY(EditAnywhere, Tooltip("What the steps can look at and change while the flow runs"))
    TArray<FFlowValue> Values;

    /** Flows with one channel do not run at the same time */
    MPROPERTY(EditAnywhere, Advanced, Tooltip("Flows with the same channel, such as Talk, do not run at the same time: a new one waits until the last is over. Empty for none"))
    FString Channel;

    MPROPERTY(EditAnywhere, Advanced, DisplayName("Can Skip"), Tooltip("Whether a player can skip to the next step that needs them"))
    bool bCanSkip = true;

    MPROPERTY()
    TArray<FFlowNode> Nodes;

    MPROPERTY()
    TArray<FGraphLink> Links;

    MPROPERTY()
    TArray<FGraphComment> Comments;

    MPROPERTY()
    TArray<FGraphGroup> Groups;
};

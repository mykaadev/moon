#pragma once

#include "Graphs/GraphKindTypes.h"
#include "Reflection/TAnyOf.h"
#include "World/MEntity.h"

// What a step reads and changes while it runs
struct FSandboxStepRun final
{
public: // Functions
    /** The number that a link brings to the input Pin, or Own without a link */
    [[nodiscard]] float GetInput(FStringView Pin, float Own) const;

    /** Gives Number to the links that start at the output Pin */
    void SetOutput(FStringView Pin, float Number);

public: // Variables
    /** The entity that the steps are about */
    MEntity Entity;

    /** The time since the step began, with this frame */
    float Elapsed = 0.0f;

    /** The time of this frame */
    float DeltaTime = 0.0f;

    /** The step that runs, and the links of the graph */
    FString Node;
    const TArray<FGraphLink>* Links = nullptr;

    /** The numbers that steps gave so far, by the id of the step and the name of the pin, such as "wait.Waited" */
    TMap<FString, float> Numbers;
};

// One step that runs: a node of a graph of steps. Each struct that derives from it is one more type of node
struct MSTRUCT(Kind, DisplayName("Step")) FSandboxStep : public FGraphStep
{
    /** Works for one frame. Returns the pin that runs the next step once this one is done, and an empty text before that */
    [[nodiscard]] virtual FStringView Run([[maybe_unused]] FSandboxStepRun& Run) const { return "Exit"; }
};

// Where the steps start
struct MSTRUCT(DisplayName("Start"), Tooltip("The steps start here when the game does")) FSandboxStartStep final : public FSandboxStep
{
    void Describe(FGraphNodeDesc& Out) const override;
};

// Waits, then goes on
struct MSTRUCT(DisplayName("Delay"), Tooltip("Waits, then goes on")) FSandboxDelayStep final : public FSandboxStep
{
    /** How long it waits */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"))
    float Seconds = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    [[nodiscard]] FStringView Run(FSandboxStepRun& Run) const override;
};

// Moves the entity
struct MSTRUCT(DisplayName("Move"), Tooltip("Moves the entity, then goes on")) FSandboxMoveStep final : public FSandboxStep
{
    /** How far it goes */
    MPROPERTY(EditAnywhere, Units("cm"))
    FVector Way = FVector(0.0f, 0.0f, 100.0f);

    /** How long it takes */
    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"))
    float Seconds = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    [[nodiscard]] FStringView Run(FSandboxStepRun& Run) const override;
};

// Goes one of two ways
struct MSTRUCT(DisplayName("Compare"), Tooltip("Goes on at Yes when Value is at least Least, or else at No")) FSandboxCompareStep final : public FSandboxStep
{
    /** The number that it looks at */
    MPROPERTY(EditAnywhere)
    float Value = 0.0f;

    /** The smallest one that is enough */
    MPROPERTY(EditAnywhere)
    float Least = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    [[nodiscard]] FStringView Run(FSandboxStepRun& Run) const override;
};

// A step in a graph
struct FSandboxStepNode final : public FGraphNode
{
    MPROPERTY(EditAnywhere)
    TAnyOf<FSandboxStep> Value;
};

// Steps that run one after the other, such as those of a door that opens and closes
struct MSTRUCT(DisplayName("Steps"), Tooltip("steps that run one after the other")) FSandboxSteps final
{
    MPROPERTY()
    TArray<FSandboxStepNode> Nodes;

    MPROPERTY()
    TArray<FGraphLink> Links;

    MPROPERTY()
    TArray<FGraphComment> Comments;

    MPROPERTY()
    TArray<FGraphGroup> Groups;

    /** The steps need one place to start */
    void Check(TArray<FGraphProblem>& Out) const;
};

#pragma once

#include "Core/Reflection/Types/TAnyOf.h"
#include "World/Graphs/Types/GraphKindTypes.h"

// What a node of the test graphs holds
struct MSTRUCT() FTestStep : public FGraphStep
{
};

// A step with an input and an output
struct FTestSayStep final : public FTestStep
{
    MPROPERTY(EditAnywhere, ClampMin(0))
    int32 Loudness = 1;

    MPROPERTY()
    int32 Secret = 0;

    void Describe(FGraphNodeDesc& Out) const override
    {
        Out.AddInput("In", "Step", true);
        Out.AddOutput("Then", "Step", false);
        Out.Summary = FString::Format("Loudness {}", Loudness);
        if (Loudness > 10)
        {
            Out.Problems.Add("is too loud");
        }
    }
};

// One answer of a choice, which is a pin of its own
struct FTestChoice final
{
    MPROPERTY(AutoId)
    FString Id;

    MPROPERTY(EditAnywhere)
    FString Text;
};

// A step with an output for each choice, and a number that comes in
struct FTestChoiceStep final : public FTestStep
{
    MPROPERTY(EditAnywhere)
    TArray<FTestChoice> Choices;

    void Describe(FGraphNodeDesc& Out) const override
    {
        Out.AddInput("In", "Step", true);
        Out.AddInput("Amount", "Float");
        for (const FTestChoice& Choice : Choices)
        {
            Out.AddOutput(Choice.Id, "Step", false);
        }
    }
};

// Gives a number to many
struct MSTRUCT() FTestNumberStep final : public FTestStep
{
    void Describe(FGraphNodeDesc& Out) const override { Out.AddOutput("Value", "Float"); }
};

// A state without pins, which arrows join; its field links to nothing
struct FTestStateStep final : public FTestStep
{
    MPROPERTY(EditAnywhere, Options("TestAnimations"))
    FString Plays;

    void Describe(FGraphNodeDesc& Out) const override { Out.AddField("Plays"); }
};

// A step that runs, with a value on each side
struct FTestWaitStep final : public FTestStep
{
    MPROPERTY(EditAnywhere, ClampMin(0))
    float Seconds = 1.0f;

    MPROPERTY(EditAnywhere)
    float Loops = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override
    {
        FTestStep::Describe(Out);
        Out.AddInput("Seconds");
        Out.AddOutput("Waited", "Float");
        Out.AddInput("Loops").Show = EGraphShow::WhenSet;
    }
};

// A step that opens: two numbers and a wait lie in a new one, and nobody says anything in it
struct MSTRUCT() FTestQuietStep final : public FTestStep
{
    void Begin(FGraphStart& Out) const override
    {
        const int32 Number = Out.Add<FTestNumberStep>(FVector2(0.0f, 0.0f));
        const int32 Wait = Out.Add<FTestWaitStep>(FVector2(300.0f, 0.0f));
        Out.Link(Number, "Value", Wait, "Seconds");
    }
};

struct FTestStepNode final : public FGraphNode
{
    MPROPERTY(EditAnywhere)
    TAnyOf<FTestStep> Value;
};

// A kind of graph with everything
struct MSTRUCT(DisplayName("Test Flow"), Tooltip("Steps for the tests")) FTestFlow final
{
    MPROPERTY()
    TArray<FTestStepNode> Nodes;

    MPROPERTY()
    TArray<FGraphLink> Links;

    MPROPERTY()
    TArray<FGraphComment> Comments;

    MPROPERTY()
    TArray<FGraphGroup> Groups;

    MPROPERTY(EditAnywhere)
    int32 Speed = 1;

    /** Nothing goes from a quiet step to a loud one */
    [[nodiscard]] static TResult<void> CanLink(const FTestStep& From, const FTestStep& To)
    {
        const FTestSayStep* const Start = dynamic_cast<const FTestSayStep*>(&From);
        const FTestSayStep* const End = dynamic_cast<const FTestSayStep*>(&To);
        return Start != nullptr && End != nullptr && Start->Loudness == 0 && End->Loudness > 5 ? MakeError("That is too sudden.") : TResult<void>();
    }

    /** Nobody says anything in a quiet step */
    [[nodiscard]] static TResult<void> CanAdd(const FTestStep& Node, const FTestStep* Holder)
    {
        const bool bLoud = dynamic_cast<const FTestSayStep*>(&Node) != nullptr && dynamic_cast<const FTestQuietStep*>(Holder) != nullptr;
        return bLoud ? MakeError("It is quiet in there.") : TResult<void>();
    }

    /** A flow has a node */
    void Check(TArray<FGraphProblem>& Out) const
    {
        if (Nodes.IsEmpty())
        {
            Out.Add(FGraphProblem("", "The flow has no steps"));
        }
    }
};

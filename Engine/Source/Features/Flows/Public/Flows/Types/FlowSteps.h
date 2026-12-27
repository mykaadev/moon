#pragma once

#include "Audio/Types/FSoundCue.h"
#include "Conditions/Types/FCondition.h"
#include "Core/Math/Libraries/LEasingLibrary.h"
#include "Flows/Types/FFlowStep.h"
#include "World/Types/ComponentsTypes.h"

// The steps that come with the engine

// Where a flow starts
struct MSTRUCT(DisplayName("Start"), Tooltip("The flow starts here")) FFlowStartStep final : public FFlowStep
{
    void Describe(FGraphNodeDesc& Out) const override;
};

// Ends the flow, also its other lines
struct MSTRUCT(DisplayName("End"), Tooltip("Ends the whole flow")) FFlowEndStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, Tooltip("What whoever ran the flow sees, such as Won. Empty when it does not matter"))
    FString Name;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
};

// Waits, then goes on
struct MSTRUCT(DisplayName("Delay"), Tooltip("Waits, then goes on")) FFlowDelayStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"))
    float Seconds = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
    [[nodiscard]] TOptional<float> GetProgress(MFlowRun& Flow) const override;
    [[nodiscard]] FString Explain(MFlowRun& Flow) const override;
};

// Waits for the game
struct MSTRUCT(DisplayName("Wait Until"), Tooltip("Waits until all of its conditions hold")) FFlowWaitUntilStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, Tooltip("What to wait for: all of these hold"))
    TArray<TAnyOf<FCondition>> Conditions;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
    [[nodiscard]] FString Explain(MFlowRun& Flow) const override;
    [[nodiscard]] FStringView GetSkipExit() const override { return FStringView(); }
    void AddValueNames(TArray<FString>& Out) const override;
};

// Goes one of two ways, by conditions
struct MSTRUCT(DisplayName("Branch"), Tooltip("Goes on at Yes when all of its conditions hold, else at No")) FFlowBranchStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, Tooltip("Goes on at Yes when all of these hold"))
    TArray<TAnyOf<FCondition>> Conditions;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
    void AddValueNames(TArray<FString>& Out) const override;
};

// Goes one of two ways, by two values
struct MSTRUCT(DisplayName("Compare"), Tooltip("Compares two values and goes on at Yes or at No")) FFlowCompareStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("The name of a role, a child or any entity. Empty for the one that the flow is about"))
    FString Who;

    MPROPERTY(EditAnywhere, Options("EntityProperties"), Tooltip("The property of the entity that it looks at. A link gives a number in its place"))
    FString Value;

    MPROPERTY(EditAnywhere, Tooltip("Goes on at Yes when this is true of Value and With"))
    EComparison Is = EComparison::AtLeast;

    MPROPERTY(EditAnywhere, Tooltip("A number, true or false, or a text"))
    FString With = "1";

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
};

// One of the ways of a Random step
struct MSTRUCT(DisplayName("Way")) FFlowChance final
{
    /** The name of its pin */
    MPROPERTY(AutoId)
    FString Id;

    MPROPERTY(EditAnywhere, ClampMin(0), Tooltip("How often it is chosen beside the others: 2 is twice as often as 1"))
    float Weight = 1.0f;
};

// Goes one of several ways, by chance
struct MSTRUCT(DisplayName("Random"), Tooltip("Goes one of its ways, by chance")) FFlowRandomStep final : public FFlowStep
{
public: // Functions
    /** A step with two ways */
    FFlowRandomStep();

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;

public: // Variables
    MPROPERTY(EditAnywhere)
    TArray<FFlowChance> Ways;
};

// One of the lines of a Side by Side step
struct MSTRUCT(DisplayName("Line")) FFlowLine final
{
    /** The name of its pin */
    MPROPERTY(AutoId)
    FString Id;

    MPROPERTY(EditAnywhere, Tooltip("The text at its pin, such as Camera"))
    FString Name;
};

// Starts several lines at once
struct MSTRUCT(DisplayName("Side by Side"), Tooltip("Starts all of its lines at once. Wait for All joins them again")) FFlowSideBySideStep final : public FFlowStep
{
public: // Functions
    /** A step with two lines */
    FFlowSideBySideStep();

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;

public: // Variables
    MPROPERTY(EditAnywhere)
    TArray<FFlowLine> Lines;
};

// Joins lines that run at once
struct MSTRUCT(DisplayName("Wait for All"), Tooltip("Goes on once every line that leads here has come")) FFlowWaitForAllStep final : public FFlowStep
{
    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
    [[nodiscard]] TOptional<float> GetProgress(MFlowRun& Flow) const override;
    [[nodiscard]] FString Explain(MFlowRun& Flow) const override;
    void Arrive(MFlowRun& Flow) const override { Update(Flow); }
    [[nodiscard]] FStringView GetSkipExit() const override { return FStringView(); }
};

// Goes round a number of times
struct MSTRUCT(DisplayName("Repeat"), Tooltip("Goes on at Again until it was there often enough, then at Done. Link the last step of the round back to it")) FFlowRepeatStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, ClampMin(0), Tooltip("How many rounds there are"))
    int32 Times = 3;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
};

// An end of the flow that a Run Flow step runs
struct MSTRUCT(DisplayName("End")) FFlowEnding final
{
    /** The name of its pin */
    MPROPERTY(AutoId)
    FString Id;

    MPROPERTY(EditAnywhere, Tooltip("The name of an End in that flow, such as Won"))
    FString Name;
};

// Runs another flow
struct MSTRUCT(DisplayName("Run Flow"), Tooltip("Runs another flow, and goes on once it is over")) FFlowRunFlowStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, DisplayName("Flow"), AssetType("Flow"))
    FAssetId Other;

    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("Whom it is about: the name of a role, a child or any entity. Empty for the one that this flow is about"))
    FString Who;

    MPROPERTY(EditAnywhere, DisplayName("Ends"), Tooltip("The ends of that flow that lead on in their own way. Any other goes on at Exit"))
    TArray<FFlowEnding> Endings;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
    void End(MFlowRun& Flow) const override;
};

// How a step changes a number
enum class EFlowChange : uint8
{
    Set,
    Add,
    Multiply,
};

// Changes a value of the flow
struct MSTRUCT(DisplayName("Set Value"), Tooltip("Changes a value of the flow")) FFlowSetValueStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, Options("GraphValues"), Tooltip("The name of a value of the flow"))
    FString Name;

    MPROPERTY(EditAnywhere)
    EFlowChange Change = EFlowChange::Set;

    MPROPERTY(EditAnywhere, Tooltip("A number, true or false, or a text. A link gives a number in its place"))
    FString To;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
    void AddValueNames(TArray<FString>& Out) const override;
};

// Gives a value of the flow
struct MSTRUCT(DisplayName("Get Value"), Tooltip("Gives a value of the flow to other steps")) FFlowGetValueStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, Options("GraphValues"), Tooltip("The name of a value of the flow"))
    FString Name;

    void Describe(FGraphNodeDesc& Out) const override;
    void Give(MFlowRun& Flow) const override;
    void AddValueNames(TArray<FString>& Out) const override;
};

// Changes a property of an entity
struct MSTRUCT(DisplayName("Set Property"), Tooltip("Changes a property of an entity, such as the strength of a light")) FFlowSetPropertyStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("The name of a role, a child or any entity. Empty for the one that the flow is about"))
    FString Who;

    MPROPERTY(EditAnywhere, Options("EntityProperties"))
    FString Property;

    MPROPERTY(EditAnywhere)
    EFlowChange Change = EFlowChange::Set;

    MPROPERTY(EditAnywhere, Tooltip("A number, true or false, or a text. A link gives a number in its place"))
    FString To;

    MPROPERTY(EditAnywhere, DisplayName("Seconds"), ClampMin(0), Units("s"), Tooltip("How long a number takes to get there. 0 changes it at once"))
    float Seconds = 0.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
    [[nodiscard]] TOptional<float> GetProgress(MFlowRun& Flow) const override;
    void Settle(MFlowRun& Flow) const override;

private: // Functions
    /** Puts the property at Share of the way */
    void Apply(MFlowRun& Flow, float Share) const;
};

// Gives a property of an entity
struct MSTRUCT(DisplayName("Get Property"), Tooltip("Gives a property of an entity to other steps")) FFlowGetPropertyStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("The name of a role, a child or any entity. Empty for the one that the flow is about"))
    FString Who;

    MPROPERTY(EditAnywhere, Options("EntityProperties"))
    FString Property;

    void Describe(FGraphNodeDesc& Out) const override;
    void Give(MFlowRun& Flow) const override;
};

// Switches an entity on or off
struct MSTRUCT(DisplayName("Turn On or Off"), Tooltip("Shows an entity and lets it run, or hides and stops it")) FFlowSwitchStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("The name of a role, a child or any entity. Empty for the one that the flow is about"))
    FString Who;

    MPROPERTY(EditAnywhere, DisplayName("On"))
    bool bOn = true;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
    void Settle(MFlowRun& Flow) const override;
};

// Moves an entity
struct MSTRUCT(DisplayName("Move"), Tooltip("Moves an entity to another one, or a way from where it is")) FFlowMoveStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("The name of a role, a child or any entity. Empty for the one that the flow is about"))
    FString Who;

    MPROPERTY(EditAnywhere, DisplayName("To"), Tooltip("The name of the entity that it goes to, such as a marker. Empty to go only the Way"))
    FString Target;

    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("How far it goes. With To, the place beside that entity"))
    FVector Way;

    MPROPERTY(EditAnywhere, ClampMin(0), Units("s"))
    float Seconds = 1.0f;

    MPROPERTY(EditAnywhere)
    EEase Ease = EEase::InOutSine;

    MPROPERTY(EditAnywhere, DisplayName("Turns"), Tooltip("Takes the direction of the entity that it goes to"))
    bool bTurns = false;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
    [[nodiscard]] TOptional<float> GetProgress(MFlowRun& Flow) const override;
    void Settle(MFlowRun& Flow) const override;
    [[nodiscard]] FString Explain(MFlowRun& Flow) const override;

private: // Functions
    /** Puts the entity at Share of the way */
    void Apply(MFlowRun& Flow, float Share) const;
};

// Tells flows and code that something happened
struct MSTRUCT(DisplayName("Send Signal"), Tooltip("Tells other flows and code that something happened")) FFlowSendStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere)
    FString Signal;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
};

// Waits for a signal
struct MSTRUCT(DisplayName("Wait for Signal"), Tooltip("Waits until code or another flow sends a signal")) FFlowWaitForSignalStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere)
    FString Signal;

    MPROPERTY(EditAnywhere, ClampMin(1), Tooltip("How often it must be sent"))
    int32 Times = 1;

    MPROPERTY(EditAnywhere, DisplayName("Count Earlier"), Tooltip("Also counts the times since the flow started, before it came here"))
    bool bCountsEarlier = false;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
    [[nodiscard]] FString Explain(MFlowRun& Flow) const override;
    [[nodiscard]] FStringView GetSkipExit() const override { return FStringView(); }
};

// Plays a sound
struct MSTRUCT(DisplayName("Play Sound"), Tooltip("Plays a sound")) FFlowSoundStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere)
    TAssetRef<ASoundAsset> Sound;

    MPROPERTY(EditAnywhere, ClampMin(0), ClampMax(1))
    float Volume = 1.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
};

// Plays an effect
struct MSTRUCT(DisplayName("Play Effect"), Tooltip("Plays an effect once, such as an explosion, and goes on at once")) FFlowEffectStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere, AssetType("Effect"), Tooltip("One that ends by itself, such as Explosion. One that loops belongs on an entity"))
    FAssetId Effect;

    MPROPERTY(EditAnywhere, DisplayName("Entity"), Tooltip("Where it plays: the name of a role, a child or any entity. Empty for the one that the flow is about"))
    FString Who;

    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("How far from the entity"))
    FVector Offset;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
};

// Writes a line on the log
struct MSTRUCT(DisplayName("Log"), Tooltip("Writes a line on the Output Log, to see that the flow came here")) FFlowLogStep final : public FFlowStep
{
    MPROPERTY(EditAnywhere)
    FString Text;

    MPROPERTY(EditAnywhere, Tooltip("A number after the text, when a link gives one"))
    float Number = 0.0f;

    void Describe(FGraphNodeDesc& Out) const override;
    void Update(MFlowRun& Flow) const override;
};

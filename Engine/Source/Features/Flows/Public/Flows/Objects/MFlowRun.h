#pragma once

#include "Conditions/Types/FConditionRun.h"
#include "Flows/Libraries/LFlowTextLibrary.h"
#include "Flows/Types/FFlow.h"
#include "Flows/Types/FFlowPlay.h"
#include "Flows/Types/FFlowState.h"
#include "World/Actions/Types/FActionRun.h"
#include "World/Objects/MKnownEntities.h"

// One run of a flow. A step uses it to leave, to read and give values, and to find the entities that it is about
class MFlowRun final
{
public: // Functions
    MFlowRun(const MFlowRun&) = delete;
    MFlowRun& operator=(const MFlowRun&) = delete;

    /** Leaves the step by Pin once its Update returns, and runs what is linked there. Call it for several pins to run several lines at once */
    void Exit(FStringView Pin = "Exit");

    /** Runs what is linked to Pin and stays in the step, such as each time that a timer goes off */
    void Fire(FStringView Pin);

    /** The value that a link brings to the input Pin of the step, or Own, the value on the node itself, without a link */
    template <typename ValueType>
    [[nodiscard]] ValueType GetInput(FStringView Pin, const ValueType& Own)
    {
        const TOptional<FString> Text = FindInput(Pin);
        return Text.IsSet() ? LFlowTextLibrary::Read<ValueType>(*Text).Get(Own) : Own;
    }

    /** The value that a link brings to the input Pin of the step, as text; not set without a link */
    [[nodiscard]] TOptional<FString> FindInput(FStringView Pin);

    /** Gives Value at the output Pin of the step. A name that is no pin only keeps the value for the step itself */
    template <typename ValueType>
    void SetOutput(FStringView Pin, const ValueType& Value)
    {
        SetOutputText(Pin, LFlowTextLibrary::Write(Value));
    }

    /** What the step gave last at Pin, or kept there; not set when it did not since the flow started */
    template <typename ValueType>
    [[nodiscard]] TOptional<ValueType> FindOutput(FStringView Pin) const
    {
        const FFlowOutput* const Found = FindOutputText(Pin);
        return Found != nullptr ? LFlowTextLibrary::Read<ValueType>(Found->Text) : TOptional<ValueType>();
    }

    /** Forgets what the step kept at Pin */
    void ClearOutput(FStringView Pin);

    /** How long the flow has been in the step, with this step of time, in seconds; 0 when it just came to it */
    [[nodiscard]] float GetTime() const;

    /** True in the first Update of the step since the flow came to it */
    [[nodiscard]] bool IsFirst() const { return bFirst; }

    /** How often the flow came to the step, with this time */
    [[nodiscard]] int32 GetCount() const;

    /** How many of the links that end at Execute of the step the flow came by since it is there, and how many there are */
    [[nodiscard]] int32 GetArrivedCount() const;
    [[nodiscard]] int32 GetArrivingCount() const;

    /** The entity named Name: who plays that part, a child of the flow's entity, or any in the world. The flow's entity for an empty name */
    [[nodiscard]] FEntity FindEntity(FStringView Name) const { return GetConditionRun().FindEntity(Name); }

    /** The entity that the flow is about; not valid when it has none */
    [[nodiscard]] FEntity GetEntity() const { return Play.Entity; }

    /** The world that it runs in */
    [[nodiscard]] class MWorld& GetWorld() const { return World; }

    /** What conditions look at */
    [[nodiscard]] FConditionRun GetConditionRun() const;

    /** Whom actions are about */
    [[nodiscard]] FActionRun GetActionRun() const;

    /** The value of the flow named Name, or null */
    [[nodiscard]] const FNamedValue* FindValue(FStringView Name) const { return GetConditionRun().FindValue(Name); }

    /** Sets the value of the flow named Name to what Text says, such as "5" */
    TResult<void> SetValue(FStringView Name, FStringView Text);

    /** How often the signal Name was sent since the flow started */
    [[nodiscard]] int32 GetSignalCount(FStringView Name) const;

    /** The id of the step that runs now */
    [[nodiscard]] FStringView GetNode() const { return Node; }

    /** What it was started with */
    [[nodiscard]] const FFlowPlay& GetPlay() const { return Play; }

    /** The flow as it was when the run started */
    [[nodiscard]] const FFlow& GetFlow() const { return Flow; }

    /** Where it is, with every node that it came to */
    [[nodiscard]] const TArray<FFlowNodeState>& GetNodes() const { return Nodes; }

    /** The name of the node Named for people: that of its step, with whom it is about */
    [[nodiscard]] FString GetTitle(FStringView Named) const;

    /** How long it has run, in seconds */
    [[nodiscard]] float GetAge() const { return Age; }

    /** A number that no other run of its world has */
    [[nodiscard]] int32 GetId() const { return Id; }

    /** True once it is over. It stays for one more step of time, so that who waits for it sees how it ended */
    [[nodiscard]] bool IsOver() const { return bOver; }

    /** The name of the End that it came to; empty for none */
    [[nodiscard]] const FString& GetEnding() const { return Ending; }

    /** Ends the whole flow with the name Name, for the step End */
    void Finish(FStringView Name);

    /** Says on the log that something in the step is not right, with the flow and the node. Each text once in a run */
    void Warn(FStringView Text);

    /** The most steps that a run comes to in one step of time, so that steps in a circle do not stop the game */
    static constexpr int32 MostSteps = 1000;

private:
    // Makes runs, and moves them on
    friend class SFlowsSubsystem;
    friend class LFlowRunsLibrary;

    /** Gives each value of the flow its start */
    void ResetValues();

    /** A run of InFlow in InWorld */
    MFlowRun(class MWorld& InWorld, FFlow InFlow, FFlowPlay InPlay, int32 InId);

    /** Gives Text at the output Pin of the step */
    void SetOutputText(FStringView Pin, FString Text);

    /** What the step gave at Pin, or null */
    [[nodiscard]] const FFlowOutput* FindOutputText(FStringView Pin) const;

private: // Variables
    /** The world that it runs in */
    MWorld& World;

    /** The flow as it was when the run started, so that a change to its file does not break it */
    FFlow Flow;

    /** What it was started with */
    FFlowPlay Play;

    /** Whom its steps found by name */
    mutable MKnownEntities Known;

    /** Its number */
    int32 Id = 0;

    /** Where it is */
    TArray<FFlowNodeState> Nodes;

    /** Its values as they are now, and the signals since it started */
    TArray<FNamedValue> Values;
    TArray<FFlowOutput> Signals;

    /** The step whose function runs now, and whether that is its first Update */
    FString Node;
    bool bFirst = false;

    /** The pins that the step leaves by, and those that it fires at, until its Update returns */
    TArray<FString> Exits;
    TArray<FString> Fired;

    /** The nodes that give values and are asked for them now, so that a circle of them ends */
    TArray<FString> Asked;

    /** The pin that an answer leaves by, with the node that it is for */
    TArray<FFlowOutput> Answers;

    /** The name of the End that it came to, and whether it is over */
    FString Ending;
    bool bOver = false;

    /** True when it was stopped from outside, and once who listens knows that it is over */
    bool bStopped = false;
    bool bTold = false;

    /** True for a flow about an entity, which ends with it */
    bool bAbout = false;

    /** True for a run that waits until its channel is free, or that was not started yet */
    bool bWaits = true;

    /** How long it has run */
    float Age = 0.0f;

    /** The steps that it came to in this step of time */
    int32 Steps = 0;

    /** What Warn said already */
    TArray<FString> Warned;
};

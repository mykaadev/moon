#pragma once

#include "Flows/Objects/MFlowRun.h"
#include "Flows/Types/FFlowEvent.h"

// Moves runs of flows from step to step
class LFlowRunsLibrary final
{
public: // Types
    /** Hears what happens in a run */
    using FListener = TFunction<void(const FFlowEvent& Event, bool bLeft)>;

public: // Functions
    LFlowRunsLibrary() = delete;

    /** Goes to the start of Run */
    static void Begin(MFlowRun& Run, const FListener& Listener);

    /** Moves each step that Run is at on by DeltaTime, and those that come after it */
    static void Advance(MFlowRun& Run, float DeltaTime, const FListener& Listener);

    /** Goes on until a step needs a player, or cannot be skipped for another reason. Comes to each node once */
    static void Skip(MFlowRun& Run, const FListener& Listener);

    /** Goes to the node Id as if Run had come there by the shortest way. False when no way leads there */
    static bool Jump(MFlowRun& Run, FStringView Id, const FListener& Listener);

    /** Ends each step that Run is at, once it is over */
    static void EndSteps(MFlowRun& Run);

    /** Puts Run where State says, and makes the world as it is after the steps that were left. Run must not have begun */
    static void Restore(MFlowRun& Run, const FFlowState& State);

    /** All that Run is */
    [[nodiscard]] static FFlowState Save(const MFlowRun& Run);

    /** The step of the node Id, or null */
    [[nodiscard]] static const FFlowStep* FindStep(const MFlowRun& Run, FStringView Id);

    /** Where Run is with the node Id; null when it did not come to it */
    [[nodiscard]] static const FFlowNodeState* FindNode(const MFlowRun& Run, FStringView Id);

    /** The same, made when there is none */
    static FFlowNodeState& EditNode(MFlowRun& Run, FStringView Id);

    /** Has the node Id give its values, when it is one that only does that */
    static void AskGiver(MFlowRun& Run, FStringView Id);

    /** True when nothing runs Step: a node without Execute that gives values */
    [[nodiscard]] static bool IsGiver(const FFlowStep& Step);

    /** Runs Work with Id as the step that runs */
    static void With(MFlowRun& Run, FStringView Id, const TFunction<void(const FFlowStep&)>& Work);

private: // Types
    /** A node to go to, and the link that leads there */
    struct FWay final
    {
        FString Node;
        FString Link;
    };

private: // Functions
    /** The links of the shortest way from the start to the node Id, and before a Wait for All also those of its other lines.
     * In the order in which the flow comes to them; empty when no way leads there */
    [[nodiscard]] static TArray<const FGraphLink*> FindWay(const MFlowRun& Run, FStringView Id);

    /** Goes each of Ways, and on from there while steps take no time */
    static void Go(MFlowRun& Run, TArray<FWay> Ways, const FListener& Listener);

    /** Comes to the node of Way, and adds the ways that it leaves by to Next */
    static void Come(MFlowRun& Run, const FWay& Way, TArray<FWay>& Next, const FListener& Listener);

    /** Runs Update of the step at Id, and adds the ways that it leaves by to Next */
    static void Update(MFlowRun& Run, FStringView Id, bool bFirst, TArray<FWay>& Next, const FListener& Listener);

    /** Leaves the step at Id by the pins that it named, and adds the ways that start there to Next */
    static void Leave(MFlowRun& Run, FStringView Id, TArray<FWay>& Next, const FListener& Listener);

    /** The ids of the nodes where Run is */
    [[nodiscard]] static TArray<FString> GetActive(const MFlowRun& Run);
};

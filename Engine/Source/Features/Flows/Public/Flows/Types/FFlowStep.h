#pragma once

#include "Core/Reflection/Types/TAnyOf.h"
#include "Flows/Types/FFlowAnswer.h"
#include "World/Graphs/Types/GraphKindTypes.h"

// A step of a flow: what one node does while the game runs. Derive your own steps from it.
// A step is the same for every run of the flow, so it keeps nothing itself. What changes is in Flow, the run
struct MSTRUCT(Kind, DisplayName("Step")) FFlowStep : public FGraphStep
{
    /** Works for one step of the game's time, from when the flow comes to it until it leaves by Flow.Exit. By default it leaves at once */
    virtual void Update(class MFlowRun& Flow) const;

    /** Ends what Update began. Runs when the flow leaves the step, and when the flow stops while it is there */
    virtual void End([[maybe_unused]] MFlowRun& Flow) const {}

    /** Runs when the flow comes to the step again while it is still there. By default it goes on as it was */
    virtual void Arrive([[maybe_unused]] MFlowRun& Flow) const {}

    /** Makes the world as it is after the step, for a flow that is loaded or skips it. Say where things end, not how far they go */
    virtual void Settle([[maybe_unused]] MFlowRun& Flow) const {}

    /** The pin that a player who skips leaves by. Empty for a step that nobody can skip, such as one that needs an answer */
    [[nodiscard]] virtual FStringView GetSkipExit() const { return "Exit"; }

    /** Adds the answers that the step waits for now to Out, for the game to show, such as those of a question */
    virtual void AddAnswers([[maybe_unused]] MFlowRun& Flow, [[maybe_unused]] TArray<FFlowAnswer>& Out) const {}

    /** What it waits for in a few words, such as "Speed > 5 (2.5 now)", for a person who tries the flow */
    [[nodiscard]] virtual FString Explain([[maybe_unused]] MFlowRun& Flow) const { return FString(); }

    /** How far it is, from 0 to 1, for a person who tries the flow. Not set when nobody can say, such as before an answer */
    [[nodiscard]] virtual TOptional<float> GetProgress([[maybe_unused]] MFlowRun& Flow) const { return TOptional<float>(); }

    /** For a node without Execute, which only gives values: gives them with Flow.SetOutput, each time that another node asks */
    virtual void Give([[maybe_unused]] MFlowRun& Flow) const {}

    /** Adds to Out the names of the values of the flow that it looks at. An empty one stands for none */
    virtual void AddValueNames([[maybe_unused]] TArray<FString>& Out) const {}
};

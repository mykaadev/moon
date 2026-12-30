#pragma once

#include "Flows/Objects/MFlowRun.h"
#include "Flows/Types/FFlowEvent.h"
#include "Flows/Types/FFlowPlay.h"
#include "Flows/Types/FFlowState.h"
#include "World/Subsystems/SSubsystem.h"
#include "World/Types/TBehaviorEvent.h"

// Every flow that runs in a world, side by side. It starts those of the scene, and moves all on in each fixed step
class SFlowsSubsystem final : public SSubsystem
{
public: // Functions
    /** Registers the subsystem with Types, which every world then makes */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    void Initialize(class MSession& Session) override;

    void OnStart(class MWorld& InWorld) override;

    void OnFixedUpdate(MWorld& InWorld, float FixedDeltaTime) override;

    void Deinitialize() override;

    /** Starts a flow about the entity About, and gives the number of its run, which all other functions take. It ends with that entity */
    TResult<int32> Play(const FAssetId& Flow, FEntity About = FEntity());

    /** Starts a flow with all that it can have. With the name of a run that Restore brought back, it goes on where that was */
    TResult<int32> Play(FFlowPlay Settings);

    /** Ends the run Id. Its steps end where they are, and a save forgets it */
    void Stop(int32 Id);

    /** Takes the run Id to the next step that needs a player, as if all before were over. False for a flow that cannot be skipped */
    bool Skip(int32 Id);

    /** Takes the run Id to the step Node, as if the flow had come there by the shortest way: each step on it makes the world as it leaves it.
     * False when no way leads there */
    bool Jump(int32 Id, FStringView Node);

    /** Leaves the step Node of the run Id by Exit, such as when a player chose an answer */
    void Answer(int32 Id, FStringView Node, FStringView Exit);

    /** Tells every run that Signal happened, for the steps that wait for it */
    void Send(FStringView Signal);

    /** The run Id, or null. One that is over stays for one more step of time */
    [[nodiscard]] MFlowRun* Find(int32 Id) const;

    /** The run that was started last with Name, or null */
    [[nodiscard]] MFlowRun* FindByName(FStringView Name) const;

    /** Every run, in the order they were started */
    [[nodiscard]] TArray<MFlowRun*> GetRuns() const;

    /** Every run that has a name, for a save, with those that are over, so that they do not start again */
    [[nodiscard]] TArray<FFlowState> Save() const;

    /** Keeps States until the flows with their names start: they then go on from there. Call it before they start, such as in OnSetup */
    void Restore(TArray<FFlowState> States);

    /** The answers that the step Node of the run Id waits for */
    [[nodiscard]] TArray<FFlowAnswer> GetAnswers(int32 Id, FStringView Node) const;

    /** What the step Node of the run Id waits for, in a few words; empty for nothing to say */
    [[nodiscard]] FString Explain(int32 Id, FStringView Node) const;

    /** How far the step Node of the run Id is, from 0 to 1; not set when nobody can say */
    [[nodiscard]] TOptional<float> GetProgress(int32 Id, FStringView Node) const;

    /** The name of the flow that Run runs, for people */
    [[nodiscard]] FString GetName(const MFlowRun& Run) const;

    /** How many flows run each other around Run: 0 for one that no other waits for */
    [[nodiscard]] int32 GetDepth(const MFlowRun& Run) const;

    /** The most flows that run each other, so that one that runs itself without a way out ends */
    static constexpr int32 MostDepth = 32;

public: // Variables
    /** A flow came to a step */
    TBehaviorEvent<const FFlowEvent&> OnStep;

    /** A flow left a step */
    TBehaviorEvent<const FFlowEvent&> OnLeft;

    /** A flow is over. Its Exit is the name of the End that it came to */
    TBehaviorEvent<const FFlowEvent&> OnEnded;

    /** A signal was sent */
    TBehaviorEvent<const FString&> OnSignal;

private: // Functions
    /** Starts the flows of the scene */
    void StartScene();

    /** Tells who listens what happened in a run */
    void Tell(const FFlowEvent& Event, bool bLeft) const;

    /** True when a save keeps Run: it has a name, nobody stopped it, and no later run took its name */
    [[nodiscard]] bool IsSaved(const MFlowRun& Run) const;

    /** Starts Run once nothing else with its channel runs */
    void Begin(MFlowRun& Run);

    /** Tells who listens which runs are over, and lets go of those that were told of in the step before */
    void LetGo();

private: // Variables
    /** The world that the flows run in; null before it starts */
    MWorld* World = nullptr;

    /** Read the flows; null when the session has none */
    class SDataLibrarySubsystem* Files = nullptr;
    const class MAssetRegistry* Assets = nullptr;

    /** The runs, each at a place that stays */
    TArray<TUniquePtr<MFlowRun>> Runs;

    /** What Restore brought back and no flow took yet, and the last of the named runs that are over */
    TArray<FFlowState> Waiting;
    TArray<FFlowState> Over;

    /** Shows the flows to a person who tries the game; null without developer tools */
    class SFlowsToolSubsystem* Tool = nullptr;

    /** True once the flows of the scene started */
    bool bStarted = false;

    /** The number of the last run */
    int32 LastId = 0;
};

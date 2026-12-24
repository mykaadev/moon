#pragma once

#include "AnimationGraphs/AnimationNodes.h"
#include "AnimationGraphs/Components/FAnimationGraphStateComponent.h"
#include "Animators/Data/FAnimatorTold.h"
#include "Animators/Data/FNotifyCall.h"
#include "Conditions/Data/FConditionRun.h"
#include "CoreMinimal.h"

struct FAnimationSet;

// Runs the graph of one entity for one step. Nodes ask it for their inputs, and play sequences through it
class MAnimationRun final
{
public: // Functions
    /** The run of InState on the entity of InWhere, which plays InSet. What happens on the way goes to InCalls and InTold */
    MAnimationRun(FAnimationGraphStateComponent& InState, const FAnimationSet& InSet, class MAnimationSets& InSets, const FAnimationNotifyRun& InWhere, int32 InDirection,
        TArray<FNotifyCall>& InCalls, TArray<FAnimatorTold>& InTold);

    /** Moves the graph on by Seconds. State.Shown is then what the character shows */
    void Step(float Seconds);

    /** Ends the notifies that last now, for another set that takes the place of this one */
    void CloseNotifies();

public: // Functions for nodes
    /** The time to move on by. It is less than a step for a state that began or ended within the step */
    [[nodiscard]] float GetSeconds() const { return Seconds; }

    /** True when the node did not run in the last step, so that it starts anew */
    [[nodiscard]] bool IsNew() const { return bNew; }

    /** The entity that the graph runs on */
    [[nodiscard]] MEntity GetEntity() const { return Where.Entity; }

    /** What the node keeps from step to step. Time, Choice and Way are its own to use */
    [[nodiscard]] FAnimationMemory& GetMemory() { return State.Memories[Node]; }

    /** The value named Name of the graph, or null */
    [[nodiscard]] const FNamedValue* FindValue(FStringView Name) const;

    /** What the node linked to the input Pin gives; nothing without a link */
    [[nodiscard]] FAnimationOutput RunInput(FStringView Pin);

    /** Plays Sequence, from Start seconds after its beginning when the node is new, and makes Out show it */
    void Play(FStringView Sequence, float Speed, EAnimationLoop Loop, float Start, FAnimationOutput& Out);

    /** Moves the state machine that is the node on, and makes Out show its state */
    void RunMachine(FAnimationOutput& Out);

private: // Types
    /** A way from one state to another */
    struct FWay final
    {
        /** The state, by its place, or IndexNone */
        int32 State = IndexNone;

        /** The arrow at its start, or IndexNone */
        int32 Arrow = IndexNone;

        /** The arrow whose sequence plays between, or IndexNone */
        int32 Between = IndexNone;

        /** How long the old state still plays */
        float Wait = 0.0f;
    };

private: // Functions
    /** Moves the node at Index on by Time, unless it ran in this step, and gives what it shows */
    FAnimationOutput RunNode(int32 Index, float Time);

    /** Moves the sequence that the node at Index plays on by Time, and starts it first when it does not play yet */
    void MovePlay(int32 Index, FStringView Sequence, float Speed, EAnimationLoop Loop, float Start, float Time);

    /** Makes the node at Index new, and ends what it plays */
    void Stop(int32 Index);

    /** Makes the nodes that lie in the node at Holder new */
    void StopInside(int32 Holder);

    /** How long the sequence of the node at Index still plays in its round; not set for one that has no end */
    [[nodiscard]] TOptional<float> GetLeft(int32 Index) const;

    /** The first way out of the state of the machine at Machine that can be taken within Time. Passed holds the states that it cannot lead to */
    [[nodiscard]] FWay FindWay(int32 Machine, float Time, const TArray<int32>& Passed);

    /** The way along the first of Arrows that can be taken within Time from the state Current */
    [[nodiscard]] FWay FindWayAlong(const TArray<int32>& Arrows, bool bNeedsRule, int32 Current, float Time, const TArray<int32>& Passed, int32 Depth);

    /** Goes along Way to another state of the machine at Machine */
    void Enter(int32 Machine, const FWay& Way);

    /** Moves the state of the machine at Machine on by Time, and gives what it shows */
    FAnimationOutput RunState(int32 Machine, float Time);

    /** Adds something to tell */
    void Tell(EAnimatorTold What, const FString& Name);

private: // Variables
    /** Where the graph is */
    FAnimationGraphStateComponent& State;

    /** What runs */
    const FAnimationProgram& Program;

    /** What it plays, and where that is read */
    const FAnimationSet& Set;
    MAnimationSets& Sets;

    /** The entity, for notifies */
    FAnimationNotifyRun Where;

    /** The direction that shows, for the events of flipbooks */
    int32 Direction = 0;

    /** What happened */
    TArray<FNotifyCall>& Calls;
    TArray<FAnimatorTold>& Told;

    /** What rules look at */
    FConditionRun Rules;

    /** The triggers that the rules of the way that is tried used, by their places among the values */
    TArray<int32> Used;

    /** The node that runs, by its place, the time that it moves on by, and whether it is new */
    int32 Node = IndexNone;
    float Seconds = 0.0f;
    bool bNew = false;

    /** The node whose sequence comes to the end of its round while the state that shows it is left, or IndexNone */
    int32 Leaving = IndexNone;
};

#pragma once

#include "Animation/AnimationGraphs/Components/CAnimationGraphStateComponent.h"
#include "Animation/AnimationGraphs/Types/AnimationNodes.h"
#include "Animation/Animators/Types/FAnimatorTold.h"
#include "Animation/Animators/Types/FNotifyCall.h"
#include "Conditions/Types/FConditionRun.h"
#include "Core/CoreMinimal.h"

struct FAnimationSet;

// Runs the graph of one entity for one step. Nodes ask it for their inputs, and play sequences through it
class MAnimationRun final
{
public: // Functions
    /** The run of InState on the entity of InWhere, which plays InSet. What happens on the way goes to InCalls and InTold */
    MAnimationRun(CAnimationGraphStateComponent& InState, const FAnimationSet& InSet, class SAnimationSetsSubsystem& InSets, const FAnimationNotifyRun& InWhere, int32 InDirection,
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
    [[nodiscard]] FEntity GetEntity() const { return Where.Entity; }

    /** What the node keeps from step to step. Time, Choice and Way are its own to use */
    [[nodiscard]] FAnimationMemory& GetMemory() { return State.Memories[Node]; }

    /** The value named Name of the graph, or null */
    [[nodiscard]] const FNamedValue* FindValue(FStringView Name) const;

    /** True when each of Conditions holds now, for the state that the node lies in */
    [[nodiscard]] bool AreTrue(TArrayView<const TAnyOf<FCondition>> Conditions);

    /** A number from 0 up to, but not including, 1. A character that starts again takes the same ones */
    [[nodiscard]] float TakeRandom();

    /** True when something is linked to the input Pin */
    [[nodiscard]] bool HasInput(FStringView Pin) const { return FindInput(Pin) != nullptr; }

    /** What the node linked to the input Pin gives; nothing without a link */
    [[nodiscard]] FAnimationOutput RunInput(FStringView Pin);

    /** For an input that something else shows in place of: true to move it on unseen, without its notifies, and false to hold it where it is. One that is neither run nor left starts anew */
    void LeaveInput(FStringView Pin, bool bGoesOn);

    /** When the sequence that the input Pin shows comes to the end of its round within the step: plays it to there, makes the input new and keeps the rest of the step for what comes next */
    [[nodiscard]] bool EndRound(FStringView Pin);

    /** Moves on what code plays over the slot that is the node, and makes Out show it. False when there is nothing. What it plays comes and goes within Blend seconds */
    [[nodiscard]] bool RunOver(FAnimationOutput& Out, float Blend);

    /** For a node that shows something else from now on: what it showed in the last step goes within Length seconds, for a character with a model */
    void StartBlend(float Length);

    /** Plays Sequence, from Start seconds after its beginning when the node is new, and makes Out show it */
    void Play(FStringView Sequence, float Speed, EAnimationLoop Loop, float Start, FAnimationOutput& Out);

    /** Plays Sequences at once, mixed by Shares, which together are 1. All are at the same part of their round, so steps stay together, and a round takes as long as they do on average.
        The one with the most share makes its notifies happen */
    void PlayTogether(const TArray<FString>& Sequences, const TArray<float>& Shares, float Speed, EAnimationLoop Loop, FAnimationOutput& Out);

    /** The recipes of the poses of this step, for a node that makes a pose of its own. It adds steps, and gives the place of the last one in FAnimationOutput::Pose */
    [[nodiscard]] TArray<FPoseStep>& GetSteps() { return State.Steps; }

    /** The pose with Share of Second in place of First, from the node Bone of the model on down, or everywhere for IndexNone. With bKeepAim that node faces as in Second.
        It is First or Second itself where one is enough */
    [[nodiscard]] int32 Mix(int32 First, int32 Second, float Share, int32 Bone = IndexNone, bool bKeepAim = false);

    /** The bone or socket called Name of the model, by its place; IndexNone when there is none, and for a character made of pictures */
    [[nodiscard]] int32 FindBone(FStringView Name) const;

    /** A place of the scene, as the model sees it */
    [[nodiscard]] FVector ToModel(const FVector& Place) const;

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

        /** How long the old state still plays, and how long it then takes to go */
        float Wait = 0.0f;
        float Blend = 0.0f;

        /** True when the old state plays to its very end first */
        bool bToTheEnd = true;
    };

    /** An input that something else shows in place of */
    struct FLeft final
    {
        /** Its node, by its place */
        int32 Node = IndexNone;

        /** The time that it moves on by */
        float Seconds = 0.0f;
    };

private: // Functions
    /** The input Pin of the node that runs, or null */
    [[nodiscard]] const FAnimationProgramInput* FindInput(FStringView Pin) const;

    /** The time that the input at Index of the node that runs moves on by: that of the level that it lies on */
    [[nodiscard]] float GetInputTime(int32 Index) const;

    /** Holds the node at Index, and what gives its inputs or lies in it, where they are */
    void Hold(int32 Index);

    /** Ends what code plays over the slot at Slot */
    void EndOver(int32 Slot, EAnimatorTold How);

    /** Makes the values about the state of the machine at Machine right, or those outside of any state for IndexNone */
    void LookAtState(int32 Machine);

    /** Moves the node at Index on by Time, unless it ran in this step, and gives what it shows */
    FAnimationOutput RunNode(int32 Index, float Time);

    /** Moves the sequence that the memory at Index plays on by Time, and starts it first when it does not play yet */
    void MovePlay(int32 Index, FStringView Sequence, float Speed, EAnimationLoop Loop, float Start, float Time);

    /** Makes the node at Index new, and ends what it plays */
    void Stop(int32 Index);

    /** Makes the nodes that lie in the node at Holder new */
    void StopInside(int32 Holder);

    /** Makes the node at Index new, and what gives its inputs or lies in it */
    void StopAll(int32 Index);

    /** How long the sequence of the node at Index still plays in its round; not set for one that has no end */
    [[nodiscard]] TOptional<float> GetLeft(int32 Index) const;

    /** The first way out of the state of the machine at Machine that can be taken within Time. Passed holds the states that it cannot lead to */
    [[nodiscard]] FWay FindWay(int32 Machine, float Time, const TArray<int32>& Passed);

    /** The way along the first of Arrows that can be taken within Time from the state Current */
    [[nodiscard]] FWay FindWayAlong(const TArray<int32>& Arrows, bool bNeedsRule, int32 Current, float Time, const TArray<int32>& Passed, int32 Depth);

    /** Goes along Way to another state of the machine at Machine, once Late seconds of the step are over. Now is the pose that it shows by then, or IndexNone for that of the last step */
    void Enter(int32 Machine, const FWay& Way, int32 Now, float Late);

    /** Makes Out show the sequence of the memory at Place */
    void Show(int32 Place, FAnimationOutput& Out);

    /** Adds the pose of Sequence at Time of its Length seconds, for a character with a model. Gives its place, or IndexNone without a clip */
    [[nodiscard]] int32 AddClip(const struct FAnimationSequence& Sequence, float Time, float Length, float Speed, bool bLoop);

    /** Makes the pose at Place of From the one that goes from the node at Index within Length seconds */
    void StartFade(int32 Index, float Length, const TArray<FPoseStep>& From, int32 Place, float Late);

    /** Moves what goes from the node at Index on by Time, and puts it into the pose of Out */
    void MixFade(int32 Index, float Time, FAnimationOutput& Out);

    /** Moves the state of the machine at Machine on by Time, and gives what it shows */
    FAnimationOutput RunState(int32 Machine, float Time);

    /** Adds something to tell */
    void Tell(EAnimatorTold What, const FString& Name);

private: // Variables
    /** Where the graph is */
    CAnimationGraphStateComponent& State;

    /** What runs */
    const FAnimationProgram& Program;

    /** What it plays, and where that is read */
    const FAnimationSet& Set;
    SAnimationSetsSubsystem& Sets;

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

    /** What to move on unseen, and what to hold, once all that shows ran */
    TArray<FLeft> Unseen;
    TArray<int32> Held;

    /** True while something runs that does not show */
    bool bUnseen = false;

    /** The node whose sequence comes to the end of its round while the state that shows it is left, or IndexNone */
    int32 Leaving = IndexNone;
};

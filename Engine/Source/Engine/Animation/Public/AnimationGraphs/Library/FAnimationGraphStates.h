#pragma once

#include "AnimationGraphs/Components/FAnimationGraphStateComponent.h"
#include "AnimationGraphs/Data/FAnimatorSave.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

// An arrow out of a state that a graph is in
struct FAnimationGraphWay final
{
    /** The names of the states that it joins, the one that it leaves in front */
    FString Name;

    /** What it waits for now; empty when it is ready */
    FString Waits;

    /** The state that it leads to, by its place in the program; IndexNone for a conduit */
    int32 To = IndexNone;
};

// The state of the graph that runs on an entity: its values, its states, and how it is saved
class FAnimationGraphStates final
{
public: // Functions
    FAnimationGraphStates() = delete;

    /** The state of the graph of Entity's Animator, made when it has none yet or another graph. Null without a graph */
    [[nodiscard]] static FAnimationGraphStateComponent* FindOrMake(MEntity Entity);

    /** Makes State one of Program, at its start. The values keep what they were when they have the same names */
    static void Begin(FAnimationGraphStateComponent& State, TSharedPtr<const FAnimationProgram> Program);

    /** Forgets all poses of State, for another mesh */
    static void ForgetPoses(FAnimationGraphStateComponent& State);

    /** Makes the values ready for a step: those that follow a property of Entity or of what is above it, and the notifies of the last step */
    static void BeginStep(FAnimationGraphStateComponent& State, MEntity Entity);

    /** Ends a step of DeltaTime seconds: triggers wait less, and the notifies among Calls from FirstCall on are kept for the next step */
    static void EndStep(FAnimationGraphStateComponent& State, float DeltaTime, const TArray<struct FNotifyCall>& Calls, int32 FirstCall);

    /** The value of the graph named Name, or null. Its place among the values of State goes to OutPlace */
    [[nodiscard]] static FNamedValue* FindValue(FAnimationGraphStateComponent& State, FStringView Name, int32& OutPlace);

    /** Makes the value at Place, when it is a trigger, wait for an arrow as long as the graph says */
    static void Hold(FAnimationGraphStateComponent& State, int32 Place);

    /** The names of the states that it is in, from the outside in */
    [[nodiscard]] static TArray<FString> GetStates(const FAnimationGraphStateComponent& State);

    /** The states in one line for people, such as "InAir › Land" for one in another and "Walk, Free" for two side by side */
    [[nodiscard]] static FString GetStateText(const FAnimationGraphStateComponent& State);

    /** The arrows out of the states that it is in */
    [[nodiscard]] static TArray<FAnimationGraphWay> FindWays(const FAnimationGraphStateComponent& State, MEntity Entity);

    /** The same as text, one line for each */
    [[nodiscard]] static TArray<FString> Explain(const FAnimationGraphStateComponent& State, MEntity Entity);

    /** Makes it be in the state at Place of the program, and in those that this one lies in, from the next step on */
    static void Go(FAnimationGraphStateComponent& State, int32 Place);

    /** Plays Sequence over the slot at Slot from the next step on, in place of what plays over it */
    static void PlayOver(FAnimationGraphStateComponent& State, int32 Slot, FStringView Sequence, const FPlayOver& How);

    /** Ends what plays over the slot at Slot. False when nothing does */
    static bool StopOver(FAnimationGraphStateComponent& State, int32 Slot);

    /** Nothing plays in Over any more */
    static void Clear(FAnimationOver& Over);

    /** Where State is */
    [[nodiscard]] static FAnimatorSave Save(const FAnimationGraphStateComponent& State);

    /** Goes to where Saved is. What the program does not have any more is left out */
    static void Restore(FAnimationGraphStateComponent& State, const FAnimatorSave& Saved);

private: // Functions
    /** The states that State is in, by their places, from the outside in */
    [[nodiscard]] static TArray<int32> FindActive(const FAnimationGraphStateComponent& State);

    /** Gives the values of State that follow a property what that is now, on Entity or on the nearest one above it that has it */
    static void Follow(FAnimationGraphStateComponent& State, MEntity Entity);

    /** Gives Out what Value, a value of Property, is on the plane Plane */
    static void ReadProperty(const FEntityProperty& Property, const void* Value, const struct FScenePlane& Plane, FNamedValue& Out);
};

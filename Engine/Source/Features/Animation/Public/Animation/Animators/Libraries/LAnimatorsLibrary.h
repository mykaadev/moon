#pragma once

#include "Animation/Animators/Types/FAnimatorNow.h"
#include "Animation/Animators/Types/FPlayOver.h"
#include "Assets/Types/FAssetId.h"
#include "Conditions/Types/FNamedValue.h"
#include "Core/CoreMinimal.h"
#include "World/Types/FEntity.h"

// Plays animations on entities with an Animator, for gameplay
class LAnimatorsLibrary final
{
public: // Functions
    LAnimatorsLibrary() = delete;

    /** Plays Sequence of the set of Entity's Animator. One that plays already goes on, so this can run in each step. False without an Animator */
    static bool Play(FEntity Entity, FStringView Sequence, float Speed = 1.0f);

    /** Plays Sequence from its start, also when it plays already. False without an Animator */
    static bool Restart(FEntity Entity, FStringView Sequence, float Speed = 1.0f);

    /**
     * Plays Sequence over the graph of Entity's Animator, where it has a Slot node with the name How.Slot, then the graph shows again. It takes
     * the place of what plays there. OnOverEnded tells the end. False without such a slot, or when the set does not have the sequence
     */
    static bool PlayOver(FEntity Entity, FStringView Sequence, const FPlayOver& How = {});

    /** Ends what plays over the slots named Slot. False when nothing does */
    static bool StopOver(FEntity Entity, FStringView Slot = {});

    /** The sequence that plays over the slots named Slot; empty for none */
    [[nodiscard]] static FString GetOver(FEntity Entity, FStringView Slot = {});

    /** Gives the number Name of the graph of Entity's Animator the value Value. False when the graph has no such number */
    static bool SetNumber(FEntity Entity, FStringView Name, float Value);

    /** Turns the flag Name of the graph on or off. False when the graph has no such flag */
    static bool SetFlag(FEntity Entity, FStringView Name, bool bValue);

    /** Gives the text Name of the graph the value Value. False when the graph has no such text */
    static bool SetText(FEntity Entity, FStringView Name, FStringView Value);

    /** Gives the direction Name of the graph the value Value, a way on the plane of the scene. False when the graph has no such direction */
    static bool SetDirection(FEntity Entity, FStringView Name, FVector2 Value);

    /** Sets a place of the graph, in the world. False when it has none called Name */
    static bool SetPlace(FEntity Entity, FStringView Name, const FVector& Value);

    /** Gives any value of the graph what Text says, such as "2.5" or "true". Fails when there is no such value, or for a text that it cannot be */
    [[nodiscard]] static TResult<void> SetValue(FEntity Entity, FStringView Name, FStringView Text);

    /** Turns the trigger Name of the graph on, until an arrow uses it or its time is over. False when the graph has no such trigger */
    static bool Fire(FEntity Entity, FStringView Name);

    /** Makes the graph go to the state named State in the next step, whatever its arrows say. False when it has no such state */
    static bool Go(FEntity Entity, FStringView State);

    /** True while the graph is in the state named State, which can lie in another one */
    [[nodiscard]] static bool IsIn(FEntity Entity, FStringView State);

    /** The names of the states that the graph is in, from the outside in; empty without a graph */
    [[nodiscard]] static TArray<FString> GetStates(FEntity Entity);

    /** The values of the graph as they are now; empty without one */
    [[nodiscard]] static TArray<FNamedValue> GetValues(FEntity Entity);

    /** Why the graph stays in its states: each arrow out of them, with what does not hold now */
    [[nodiscard]] static TArray<FString> Explain(FEntity Entity);

    /** Where the graph of Entity's Animator is, for the save of a game */
    [[nodiscard]] static struct FAnimatorSave Save(FEntity Entity);

    /** Goes to where Saved is. False without a graph */
    static bool Restore(FEntity Entity, const FAnimatorSave& Saved);

    /** Makes Entity's Animator look along Facing, a way on the plane of the scene. A zero way changes nothing */
    static void Face(FEntity Entity, FVector2 Facing);

    /** Shows the pictures of Set in place of those of Layer, or of all layers when Layer is empty. An invalid Set takes the skin off */
    static void Dress(FEntity Entity, FStringView Layer, FAssetId Set);

    /** What Entity's Animator shows since the last step, or what its layer Layer does */
    [[nodiscard]] static FAnimatorNow GetNow(FEntity Entity, FStringView Layer = {});

    /** The boxes named Name of what shows now, on all layers, or all of them for an empty name */
    [[nodiscard]] static TArray<FAnimatorBox> FindBoxes(FEntity Entity, FStringView Name = {});

    /**
     * Changes Sprite, that of Entity, to what an Animator shows on it after Seconds of the first sequence that it plays, for pictures
     * outside of play. False when none does. Session has the files, as a world that does not play knows none
     */
    static bool ShowAt(FEntity Entity, float Seconds, class MSession& Session, struct CSpriteComponent& Sprite);

    /** The same for a character with a model: the pose of Entity's mesh. Null when no Animator moves it, or while the mesh is read */
    [[nodiscard]] static TSharedPtr<const struct FMeshPose> PoseAt(FEntity Entity, float Seconds, MSession& Session);

private: // Functions
    /** The set that Entity's Animator plays, or null */
    [[nodiscard]] static const struct FAnimationSet* FindSet(FEntity Entity);

    /** The set that Entity's Animator plays, with what it shows at its start in Shown, and its graph in State. Null when there is nothing to play */
    [[nodiscard]] static const FAnimationSet* FindStart(FEntity Entity, MSession& Session, struct CAnimatorStateComponent& Shown, struct CAnimationGraphStateComponent& State);

    /** The value Name of the graph of Entity's Animator, to change it, or null when there is none of the kind Kind */
    [[nodiscard]] static FNamedValue* FindValue(FEntity Entity, FStringView Name, EValueKind Kind);
};

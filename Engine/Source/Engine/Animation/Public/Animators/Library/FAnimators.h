#pragma once

#include "Animators/Data/FAnimatorNow.h"
#include "Assets/FAssetId.h"
#include "Conditions/Data/FNamedValue.h"
#include "CoreMinimal.h"
#include "World/MEntity.h"

// Plays animations on entities with an Animator, for gameplay
class FAnimators final
{
public: // Functions
    FAnimators() = delete;

    /** Plays Sequence of the set of Entity's Animator. One that plays already goes on, so this can run in each step. False without an Animator */
    static bool Play(MEntity Entity, FStringView Sequence, float Speed = 1.0f);

    /** Plays Sequence from its start, also when it plays already. False without an Animator */
    static bool Restart(MEntity Entity, FStringView Sequence, float Speed = 1.0f);

    /** Gives the number Name of the blueprint of Entity's Animator the value Value. False when the blueprint has no such number */
    static bool SetNumber(MEntity Entity, FStringView Name, float Value);

    /** Turns the flag Name of the blueprint on or off. False when the blueprint has no such flag */
    static bool SetFlag(MEntity Entity, FStringView Name, bool bValue);

    /** Gives the text Name of the blueprint the value Value. False when the blueprint has no such text */
    static bool SetText(MEntity Entity, FStringView Name, FStringView Value);

    /** Gives the direction Name of the blueprint the value Value, a way on the plane of the scene. False when the blueprint has no such direction */
    static bool SetDirection(MEntity Entity, FStringView Name, FVector2 Value);

    /** Gives any value of the blueprint what Text says, such as "2.5" or "true". Fails when there is no such value, or for a text that it cannot be */
    [[nodiscard]] static TResult<void> SetValue(MEntity Entity, FStringView Name, FStringView Text);

    /** Turns the trigger Name of the blueprint on, until an arrow uses it or its time is over. False when the blueprint has no such trigger */
    static bool Fire(MEntity Entity, FStringView Name);

    /** Makes the blueprint go to the state named State in the next step, whatever its arrows say. False when it has no such state */
    static bool Go(MEntity Entity, FStringView State);

    /** True while the blueprint is in the state named State, which can lie in another one */
    [[nodiscard]] static bool IsIn(MEntity Entity, FStringView State);

    /** The names of the states that the blueprint is in, from the outside in; empty without a blueprint */
    [[nodiscard]] static TArray<FString> GetStates(MEntity Entity);

    /** The values of the blueprint as they are now; empty without one */
    [[nodiscard]] static TArray<FNamedValue> GetValues(MEntity Entity);

    /** Why the blueprint stays in its states: each arrow out of them, with what does not hold now */
    [[nodiscard]] static TArray<FString> Explain(MEntity Entity);

    /** Where the blueprint of Entity's Animator is, for the save of a game */
    [[nodiscard]] static struct FAnimatorSave Save(MEntity Entity);

    /** Goes to where Saved is. False without a blueprint */
    static bool Restore(MEntity Entity, const FAnimatorSave& Saved);

    /** Makes Entity's Animator look along Facing, a way on the plane of the scene. A zero way changes nothing */
    static void Face(MEntity Entity, FVector2 Facing);

    /** Shows the pictures of Set in place of those of Layer, or of all layers when Layer is empty. An invalid Set takes the skin off */
    static void Dress(MEntity Entity, FStringView Layer, FAssetId Set);

    /** What Entity's Animator does since the last step */
    [[nodiscard]] static FAnimatorNow GetNow(MEntity Entity);

    /** The boxes named Name of the sequence that plays, or all of them for an empty name */
    [[nodiscard]] static TArray<FAnimatorBox> FindBoxes(MEntity Entity, FStringView Name = {});

    /**
     * Changes Sprite, that of Entity, to what an Animator shows on it after Seconds of the first sequence that it plays, for pictures
     * outside of play. False when none does. Session has the files, as a world that does not play knows none
     */
    static bool ShowAt(MEntity Entity, float Seconds, class MSession& Session, struct FSpriteComponent& Sprite);

private: // Functions
    /** The value Name of the blueprint of Entity's Animator, to change it, or null when there is none of the kind Kind */
    [[nodiscard]] static FNamedValue* FindValue(MEntity Entity, FStringView Name, EValueKind Kind);
};

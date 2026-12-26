#pragma once

#include "Animation/Animators/Components/CAnimatorStateComponent.h"
#include "Core/CoreMinimal.h"

// What each layer of an Animator shows
class LAnimatorPlaysLibrary final
{
public: // Functions
    LAnimatorPlaysLibrary() = delete;

    /** What Layer, by its name in Set, shows: something of its own, or what the rest does */
    [[nodiscard]] static const FAnimatorPlay& Find(const CAnimatorStateComponent& State, const struct FAnimationSet& Set, FStringView Layer);

    /** The sequence of Set that Play plays. One that plays nothing yet stands in the first one. Null when the set does not have it */
    [[nodiscard]] static const struct FAnimationSequence* FindSequence(const FAnimationSet& Set, const FAnimatorPlay& Play);

    /** How much of its round is over, from 0 to 1 */
    [[nodiscard]] static float GetShare(const FAnimatorPlay& Play);

    /** Turns Play, which plays Sequence, to Facing */
    static void Turn(FAnimatorPlay& Play, const FAnimationSequence& Sequence, FVector2 Facing);

    /** Makes State what Graph shows after its last step, with Facing where that says no direction. What it showed stays while it gives nothing new */
    static void Take(CAnimatorStateComponent& State, const struct CAnimationGraphStateComponent& Graph, const FAnimationSet& Set, FVector2 Facing);

private: // Functions
    /** Makes Play what the memory at Place plays, turned to Facing */
    static void TakeOne(FAnimatorPlay& Play, const CAnimationGraphStateComponent& Graph, int32 Place, const FAnimationSet& Set, FVector2 Facing);
};

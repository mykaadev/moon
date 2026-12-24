#pragma once

#include "Animators/Data/FAnimatorNow.h"
#include "Assets/FAssetId.h"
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

    /** Makes Entity's Animator look along Facing, a way on the plane of the scene. A zero way changes nothing */
    static void Face(MEntity Entity, FVector2 Facing);

    /** Shows the pictures of Set in place of those of Layer, or of all layers when Layer is empty. An invalid Set takes the skin off */
    static void Dress(MEntity Entity, FStringView Layer, FAssetId Set);

    /** What Entity's Animator does since the last step */
    [[nodiscard]] static FAnimatorNow GetNow(MEntity Entity);

    /** The boxes named Name of the sequence that plays, or all of them for an empty name */
    [[nodiscard]] static TArray<FAnimatorBox> FindBoxes(MEntity Entity, FStringView Name = {});

    /** Changes Sprite, that of Entity, to what an Animator shows on it after Seconds of its first sequence, for pictures outside of play. False when none does */
    static bool ShowAt(MEntity Entity, float Seconds, class MAnimationSets& Sets, struct FSpriteComponent& Sprite);
};

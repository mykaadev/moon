#pragma once

#include "AnimationSets/Data/FAnimationSet.h"
#include "CoreMinimal.h"

// Where a character stands on a canvas, in points
struct FCharacterPlace final
{
    /** The place of its entity */
    FVector2 Origin;

    /** How many points a centimeter takes */
    float Scale = 1.0f;
};

// The space that a character needs around its entity, in centimeters, with Y down
struct FCharacterRoom final
{
    /** The corners */
    FVector2 Low = FVector2(-1.0f, -1.0f);
    FVector2 High = FVector2(1.0f, 1.0f);

    /** Makes it hold a box as well */
    void Include(FVector2 Middle, FVector2 Half);
};

// Draws a character as an Animator shows it, for windows that have no scene
class SCharacter final
{
public: // Functions
    SCharacter() = delete;

    /** Makes Room hold every picture of Sequence, in all directions and layers of Set */
    static void Measure(class MEditorContext& Editor, const FAnimationSet& Set, const FAnimationSequence& Sequence, FCharacterRoom& Room);

    /** The place and the size at which Room fits in Size points */
    [[nodiscard]] static FCharacterPlace Fit(const FCharacterRoom& Room, FVector2 Size);

    /** Draws the layers over each other at Share of the round of Sequence, with the skins of Animator */
    static void Draw(const class SUICanvas& Canvas, MEditorContext& Editor, const struct FAnimatorComponent& Animator, const FAnimationSet& Set, const FAnimationSequence& Sequence,
        int32 Direction, float Share, const FCharacterPlace& Place);
};

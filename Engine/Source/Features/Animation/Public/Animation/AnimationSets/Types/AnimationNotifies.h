#pragma once

#include "Animation/AnimationSets/Types/FAnimationNotify.h"
#include "World/Actions/Types/FAction.h"

// The notifies that come with the engine

// Tells gameplay a name
struct MSTRUCT(DisplayName("Name"), Tooltip("Tells the behaviors of the entity a name, such as Footstep")) FNameNotify final : public FAnimationNotify
{
    MPROPERTY(EditAnywhere, Tooltip("What the behaviors hear, such as Footstep"))
    FString Name;

    void OnBegin(const FAnimationNotifyRun& Run) const override;
    void OnEnd(const FAnimationNotifyRun& Run) const override;
    [[nodiscard]] FString GetText() const override { return Name; }
    [[nodiscard]] FString FindProblem() const override;
};

// Does an action
struct MSTRUCT(DisplayName("Do"), Shows("Action"), Tooltip("Does something at once, such as to play a sound")) FDoNotify final : public FAnimationNotify
{
    MPROPERTY(EditAnywhere)
    TAnyOf<FAction> Action;

    void OnBegin(const FAnimationNotifyRun& Run) const override;
    [[nodiscard]] FString FindProblem() const override;
};

// A named rectangle that is there while its range lasts, such as the reach of a sword
struct MSTRUCT(DisplayName("Box"), Tooltip("A named rectangle that is there while its range lasts, such as the reach of a sword")) FBoxNotify final : public FAnimationNotify
{
    MPROPERTY(EditAnywhere, Tooltip("What gameplay asks for, such as Hit"))
    FString Name = "Hit";

    MPROPERTY(EditAnywhere, Units("cm"), Tooltip("The middle, from the entity: X to the right and Y up. A mirrored sequence mirrors it"))
    FVector2 Middle;

    MPROPERTY(EditAnywhere, ClampMin(0), Units("cm"))
    FVector2 Size = FVector2(50.0f, 50.0f);

    [[nodiscard]] FString GetText() const override { return Name; }
    [[nodiscard]] EAnimationArt GetArt() const override { return EAnimationArt::Pictures; }
    [[nodiscard]] FString FindProblem() const override;
};

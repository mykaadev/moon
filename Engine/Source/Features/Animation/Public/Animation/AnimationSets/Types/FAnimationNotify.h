#pragma once

#include "Animation/AnimationSets/Types/EAnimationArt.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/TAnyOf.h"
#include "World/Types/FEntity.h"

// Where a notify happens
struct FAnimationNotifyRun final
{
    /** The entity whose Animator plays */
    FEntity Entity;

    /** The name of the sequence that plays */
    FString Sequence;

    /** True when the sequence shows mirrored now */
    bool bMirror = false;
};

// Something that happens while a sequence plays: at a moment, or for as long as a range lasts. Each struct that derives from it is one more type to pick
struct MSTRUCT(Kind, DisplayName("Notify")) FAnimationNotify
{
    FAnimationNotify() = default;
    FAnimationNotify(const FAnimationNotify&) = default;
    FAnimationNotify& operator=(const FAnimationNotify&) = default;
    virtual ~FAnimationNotify() = default;

    /** Runs at the moment, or when the range starts */
    virtual void OnBegin([[maybe_unused]] const FAnimationNotifyRun& Run) const {}

    /** Runs in each step while the range lasts */
    virtual void OnTick([[maybe_unused]] const FAnimationNotifyRun& Run, [[maybe_unused]] float DeltaTime) const {}

    /** Runs when the range ends, also when the sequence stops before that */
    virtual void OnEnd([[maybe_unused]] const FAnimationNotifyRun& Run) const {}

    /** What the timeline writes on it; empty for the name of its type */
    [[nodiscard]] virtual FString GetText() const { return FString(); }

    /** The characters that it works on */
    [[nodiscard]] virtual EAnimationArt GetArt() const { return EAnimationArt::Any; }

    /** What is wrong with its values, in words for a person; empty when all is well */
    [[nodiscard]] virtual FString FindProblem() const { return FString(); }
};

#include "Animation/AnimationSets/Types/AnimationNotifies.h"

#include "Animation/Animators/Types/FAnimatorEvents.h"
#include "World/Objects/MWorld.h"

static constexpr FLogCategory LogAnimation = FLogCategory("Animation");

void FNameNotify::OnBegin(const FAnimationNotifyRun& Run) const
{
    if (const FAnimatorEvents* const Events = Run.Entity.FindComponent<FAnimatorEvents>())
    {
        Events->OnNotify.Broadcast(*Run.Entity.GetWorld(), Name);
    }
}

void FNameNotify::OnEnd(const FAnimationNotifyRun& Run) const
{
    if (const FAnimatorEvents* const Events = Run.Entity.FindComponent<FAnimatorEvents>())
    {
        Events->OnNotifyEnd.Broadcast(*Run.Entity.GetWorld(), Name);
    }
}

FString FNameNotify::FindProblem() const
{
    return Name.IsEmpty() ? "has no name to tell" : FString();
}

void FDoNotify::OnBegin(const FAnimationNotifyRun& Run) const
{
    if (!Action.IsSet())
    {
        return;
    }
    FActionRun Each;
    Each.Entity = Run.Entity;
    Each.bMirror = Run.bMirror;
    if (const TResult<void> Done = Action.Get()->Run(Each); Done.IsError())
    {
        LLogLibrary::Warning(LogAnimation, "'{}' of '{}': {}", Run.Sequence, Run.Entity.GetName(), Done.GetError().Message);
    }
}

FString FDoNotify::FindProblem() const
{
    return Action.IsSet() ? Action.Get()->FindProblem() : FString("does nothing");
}

FString FBoxNotify::FindProblem() const
{
    return Name.IsEmpty() ? "is a box without a name" : FString();
}

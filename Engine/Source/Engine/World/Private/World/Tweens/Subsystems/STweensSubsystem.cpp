#include "World/Tweens/Subsystems/STweensSubsystem.h"

#include "World/Registries/MComponentRegistry.h"

void STweensSubsystem::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Types.RegisterSubsystem<STweensSubsystem>(MoveTemp(Type));
}

FTweenHandle STweensSubsystem::Start(FTween Tween)
{
    // The binding shows the start value at once, so nothing jumps before the first update
    ENGINE_CHECKF(Tween.Apply, "A tween starts with a binding.");
    Tween.Id = NextId++;
    Tween.Apply(GetProgress(Tween, 0.0f));
    Tweens.Add(MakeUnique<FTween>(MoveTemp(Tween)));
    FTweenHandle Handle;
    Handle.Id = Tweens.Last()->Id;
    return Handle;
}

float STweensSubsystem::GetProgress(const FTween& Tween, float Alpha)
{
    // A yoyo's odd passes go back
    const bool bBack = Tween.Loop == ETweenLoop::Yoyo && Tween.PassesDone % 2 == 1;
    const float Time = bBack ? 1.0f - Alpha : Alpha;
    return Tween.Curve.IsSet() ? Tween.Curve->Evaluate(Time) : LEasingLibrary::Apply(Tween.Ease, Time);
}

void STweensSubsystem::OnUpdate(MWorld&, float DeltaTime)
{
    // Tweens started by callbacks begin next update; ended ones stay until the loop finishes
    bUpdating = true;
    const int32 Count = Tweens.Num();
    TArray<TFunction<void()>> Completed;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        FTween& Tween = *Tweens[Index];
        if (Tween.bEnded)
        {
            continue;
        }
        if (Tween.bTiedToEntity && !Tween.Entity.IsValid())
        {
            Tween.bEnded = true;
        }

        // The binding may have stopped the tween itself, which then does not complete
        else if (Advance(Tween, DeltaTime) && !Tween.bEnded)
        {
            Tween.bEnded = true;
            if (Tween.OnComplete)
            {
                Completed.Add(Tween.OnComplete);
            }
        }
    }
    bUpdating = false;
    RemoveEnded();
    for (const TFunction<void()>& Function : Completed)
    {
        Function();
    }
}

bool STweensSubsystem::Advance(FTween& Tween, float DeltaTime)
{
    if (Tween.bPaused)
    {
        return false;
    }
    Tween.Elapsed += DeltaTime;
    const float Running = Tween.Elapsed - Tween.Delay;
    if (Running < 0.0f)
    {
        return false;
    }

    // Each finished pass counts; the last one ends at the end value
    float Alpha = Tween.Duration > 0.0f ? Running / Tween.Duration : 1.0f;
    while (Alpha >= 1.0f && (Tween.Loops < 0 || Tween.PassesDone + 1 < Tween.Loops))
    {
        ++Tween.PassesDone;
        Tween.Elapsed -= Tween.Duration;
        Alpha -= 1.0f;
        if (Tween.Duration <= 0.0f)
        {
            break;
        }
    }
    Tween.Apply(GetProgress(Tween, LMathLibrary::Min(Alpha, 1.0f)));
    return Alpha >= 1.0f;
}

void STweensSubsystem::Cancel(FTweenHandle Handle)
{
    if (FTween* const Tween = FindTween(Handle.Id))
    {
        Tween->bEnded = true;
        RemoveEnded();
    }
}

void STweensSubsystem::Complete(FTweenHandle Handle)
{
    FTween* const Tween = FindTween(Handle.Id);
    if (Tween == nullptr)
    {
        return;
    }

    // The end of the last pass: forth, or back for a yoyo that ends on an odd pass
    Tween->PassesDone = Tween->Loops > 0 ? Tween->Loops - 1 : Tween->PassesDone;
    Tween->bEnded = true;
    if (!Tween->bTiedToEntity || Tween->Entity.IsValid())
    {
        Tween->Apply(GetProgress(*Tween, 1.0f));
    }
    const TFunction<void()> OnComplete = Tween->OnComplete;
    RemoveEnded();
    if (OnComplete)
    {
        OnComplete();
    }
}

void STweensSubsystem::SetPaused(FTweenHandle Handle, bool bPaused)
{
    if (FTween* const Tween = FindTween(Handle.Id))
    {
        Tween->bPaused = bPaused;
    }
}

bool STweensSubsystem::IsActive(FTweenHandle Handle) const
{
    return FindTween(Handle.Id) != nullptr;
}

int32 STweensSubsystem::GetActiveCount() const
{
    int32 Count = 0;
    for (const TUniquePtr<FTween>& Tween : Tweens)
    {
        Count += Tween->bEnded ? 0 : 1;
    }
    return Count;
}

void STweensSubsystem::CancelAll(FEntity Entity)
{
    for (const TUniquePtr<FTween>& Tween : Tweens)
    {
        Tween->bEnded = Tween->bEnded || (Tween->bTiedToEntity && Tween->Entity == Entity);
    }
    RemoveEnded();
}

STweensSubsystem::FTween* STweensSubsystem::FindTween(uint64 Id) const
{
    const TUniquePtr<FTween>* const Found = Tweens.FindByPredicate([Id](const TUniquePtr<FTween>& Tween)
    {
        return Tween->Id == Id && !Tween->bEnded;
    });
    return Found != nullptr ? Found->Get() : nullptr;
}

void STweensSubsystem::RemoveEnded()
{
    if (!bUpdating)
    {
        Tweens.RemoveAll([](const TUniquePtr<FTween>& Tween)
        {
            return Tween->bEnded;
        });
    }
}

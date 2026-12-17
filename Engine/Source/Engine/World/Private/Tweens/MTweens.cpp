#include "Tweens/MTweens.h"

#include "Components/MComponentRegistry.h"

void MTweens::RegisterSubsystem(MComponentRegistry& Types)
{
    FSubsystemType Type;
    Type.Group = ETickGroup::Late;
    Types.RegisterSubsystem<MTweens>(MoveTemp(Type));
}

FTweenHandle MTweens::Start(FTween Tween)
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

float MTweens::GetProgress(const FTween& Tween, float Alpha)
{
    // A yoyo's odd passes go back
    const bool bBack = Tween.Loop == ETweenLoop::Yoyo && Tween.PassesDone % 2 == 1;
    const float Time = bBack ? 1.0f - Alpha : Alpha;
    return Tween.Curve.IsSet() ? Tween.Curve->Evaluate(Time) : FEasing::Apply(Tween.Ease, Time);
}

void MTweens::OnUpdate(MWorld&, float DeltaTime)
{
    // Tweens that callbacks start now begin at the next update; those that end, or that a
    // callback stops, stay in place until the loop is done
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

bool MTweens::Advance(FTween& Tween, float DeltaTime)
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
    Tween.Apply(GetProgress(Tween, FMath::Min(Alpha, 1.0f)));
    return Alpha >= 1.0f;
}

void MTweens::Cancel(FTweenHandle Handle)
{
    if (FTween* const Tween = FindTween(Handle.Id))
    {
        Tween->bEnded = true;
        RemoveEnded();
    }
}

void MTweens::Complete(FTweenHandle Handle)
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

void MTweens::SetPaused(FTweenHandle Handle, bool bPaused)
{
    if (FTween* const Tween = FindTween(Handle.Id))
    {
        Tween->bPaused = bPaused;
    }
}

bool MTweens::IsActive(FTweenHandle Handle) const
{
    return FindTween(Handle.Id) != nullptr;
}

int32 MTweens::GetActiveCount() const
{
    int32 Count = 0;
    for (const TUniquePtr<FTween>& Tween : Tweens)
    {
        Count += Tween->bEnded ? 0 : 1;
    }
    return Count;
}

void MTweens::CancelAll(MEntity Entity)
{
    for (const TUniquePtr<FTween>& Tween : Tweens)
    {
        Tween->bEnded = Tween->bEnded || (Tween->bTiedToEntity && Tween->Entity == Entity);
    }
    RemoveEnded();
}

MTweens::FTween* MTweens::FindTween(uint64 Id) const
{
    const TUniquePtr<FTween>* const Found = Tweens.FindByPredicate([Id](const TUniquePtr<FTween>& Tween)
    {
        return Tween->Id == Id && !Tween->bEnded;
    });
    return Found != nullptr ? Found->Get() : nullptr;
}

void MTweens::RemoveEnded()
{
    if (!bUpdating)
    {
        Tweens.RemoveAll([](const TUniquePtr<FTween>& Tween)
        {
            return Tween->bEnded;
        });
    }
}

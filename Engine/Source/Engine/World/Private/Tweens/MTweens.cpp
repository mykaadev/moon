#include "Tweens/MTweens.h"

#include "Components/MComponentRegistry.h"

void MTweens::RegisterSubsystem(MComponentRegistry& Types)
{
    Types.RegisterSubsystem<MTweens>({
        .Group = ETickGroup::Late,
        .Create = []()
        {
            return TUniquePtr<MSubsystem>(MakeUnique<MTweens>());
        },
    });
}

FTweenHandle MTweens::Start(FTween Tween)
{
    // The binding shows the start value at once, so nothing jumps before the first update
    Tween.Id = NextId++;
    if (Tween.Apply)
    {
        Tween.Apply(GetProgress(Tween, 0.0f));
    }
    Tweens.Add(MoveTemp(Tween));
    return {.Id = Tweens.Last().Id};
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
    // Tweens that callbacks start now begin at the next update; ended ones are removed after
    const int32 Count = Tweens.Num();
    TArray<uint64> Ended;
    TArray<TFunction<void()>> Completed;
    for (int32 Index = 0; Index < Count; ++Index)
    {
        FTween& Tween = Tweens[Index];
        if (Tween.bTiedToEntity && !Tween.Entity.IsValid())
        {
            Ended.Add(Tween.Id);
            continue;
        }
        if (Tween.bPaused)
        {
            continue;
        }
        Tween.Elapsed += DeltaTime;
        const float Running = Tween.Elapsed - Tween.Delay;
        if (Running < 0.0f)
        {
            continue;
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
        if (Alpha >= 1.0f)
        {
            Tween.Apply(GetProgress(Tween, 1.0f));
            Ended.Add(Tween.Id);
            if (Tween.OnComplete)
            {
                Completed.Add(Tween.OnComplete);
            }
            continue;
        }
        Tween.Apply(GetProgress(Tween, Alpha));
    }
    for (const uint64 Id : Ended)
    {
        Tweens.RemoveAll([Id](const FTween& Tween) { return Tween.Id == Id; });
    }
    for (const TFunction<void()>& Function : Completed)
    {
        Function();
    }
}

void MTweens::Cancel(FTweenHandle Handle)
{
    Tweens.RemoveAll([Handle](const FTween& Tween) { return Tween.Id == Handle.Id; });
}

void MTweens::Complete(FTweenHandle Handle)
{
    FTween* const Tween = Find(Handle.Id);
    if (Tween == nullptr)
    {
        return;
    }

    // The end of the last pass: forth, or back for a yoyo that ends on an odd pass
    Tween->PassesDone = Tween->Loops > 0 ? Tween->Loops - 1 : Tween->PassesDone;
    if (!Tween->bTiedToEntity || Tween->Entity.IsValid())
    {
        Tween->Apply(GetProgress(*Tween, 1.0f));
    }
    const TFunction<void()> OnComplete = Tween->OnComplete;
    Cancel(Handle);
    if (OnComplete)
    {
        OnComplete();
    }
}

void MTweens::SetPaused(FTweenHandle Handle, bool bPaused)
{
    if (FTween* const Tween = Find(Handle.Id))
    {
        Tween->bPaused = bPaused;
    }
}

bool MTweens::IsActive(FTweenHandle Handle) const
{
    for (const FTween& Tween : Tweens)
    {
        if (Tween.Id == Handle.Id)
        {
            return true;
        }
    }
    return false;
}

void MTweens::CancelAll(MEntity Entity)
{
    Tweens.RemoveAll([Entity](const FTween& Tween) { return Tween.bTiedToEntity && Tween.Entity == Entity; });
}

MTweens::FTween* MTweens::Find(uint64 Id)
{
    for (FTween& Tween : Tweens)
    {
        if (Tween.Id == Id)
        {
            return &Tween;
        }
    }
    return nullptr;
}

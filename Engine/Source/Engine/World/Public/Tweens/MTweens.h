#pragma once

#include "CoreMinimal.h"
#include "Math/FCurve.h"
#include "Math/Library/FEasing.h"
#include "Tweens/Library/FTweenValues.h"
#include "Tweens/TweensTypes.h"
#include "World/MEntity.h"
#include "World/MSubsystem.h"

// The tweens of a world: values that change from A to B over time along an easing, for the
// small motions that make a game feel alive, such as a counter that pulses or a ship that
// flashes. Every world the application makes has one. A tween is described, then bound to what it changes, which
// starts it; it runs in game time, so it pauses with the world and follows its time scale.
// A tween tied to an entity ends when the entity goes
//
//     MTweens& Tweens = *World.FindSubsystem<MTweens>();
//     Tweens.Create(1.0f, 1.3f, 0.15f).WithEase(EEase::OutQuad).WithLoops(2, ETweenLoop::Yoyo).WithEntity(Base)
//         .Bind([Base](float Scale) { Base.EditComponent<FTransformComponent>().Local.Scale = FVector(Scale); });
class MTweens final : public MSubsystem
{
private: // Types
    // One tween, as it runs
    struct FTween final
    {
        /** Its number */
        uint64 Id = 0;

        /** Seconds per pass, and seconds to wait first */
        float Duration = 0.0f;
        float Delay = 0.0f;

        /** The easing, or the curve that replaces it */
        EEase Ease = EEase::Linear;
        TOptional<FCurve> Curve;

        /** Passes to run, -1 for forever, and what each new pass does */
        int32 Loops = 1;
        ETweenLoop Loop = ETweenLoop::Restart;

        /** The entity it is tied to, when bTiedToEntity */
        MEntity Entity{};
        bool bTiedToEntity = false;

        /** Gives the value at a progress from 0 to 1, eased */
        TFunction<void(float)> Apply;

        /** Called when it finishes */
        TFunction<void()> OnComplete;

        /** Seconds since it was started, and the passes finished */
        float Elapsed = 0.0f;
        int32 PassesDone = 0;

        /** True while it is held */
        bool bPaused = false;

        /** True once it finished or was stopped; it goes when no update runs */
        bool bEnded = false;
    };

public: // Types
    // A tween being described: each With sets one thing, and Bind starts it
    template <typename ValueType>
    class TBuilder final
    {
    public: // Functions
        /** A tween of Tweens from From to To over Duration seconds */
        TBuilder(MTweens& InTweens, ValueType InFrom, ValueType InTo, float Duration)
            : Tweens(InTweens), From(InFrom), To(InTo)
        {
            Tween.Duration = FMath::Max(Duration, 0.0f);
        }

        /** Moves along Ease; Linear by default */
        TBuilder& WithEase(EEase Ease)
        {
            Tween.Ease = Ease;
            return *this;
        }

        /** Moves along Curve instead of an easing: its value at the time's progress, from 0 to 1, is the change's progress */
        TBuilder& WithCurve(const FCurve& Curve)
        {
            Tween.Curve = Curve;
            return *this;
        }

        /** Waits Seconds before it starts; the value is From while it waits */
        TBuilder& WithDelay(float Seconds)
        {
            Tween.Delay = FMath::Max(Seconds, 0.0f);
            return *this;
        }

        /** Runs Count passes, or forever for -1, each starting again or coming back as Loop says */
        TBuilder& WithLoops(int32 Count, ETweenLoop Loop = ETweenLoop::Restart)
        {
            Tween.Loops = Count;
            Tween.Loop = Loop;
            return *this;
        }

        /** Ends the tween when Entity is destroyed, so the binding never touches a gone entity */
        TBuilder& WithEntity(MEntity Entity)
        {
            Tween.Entity = Entity;
            Tween.bTiedToEntity = true;
            return *this;
        }

        /** Calls Function once the tween finishes its last pass, or is finished early; not when it is cancelled */
        TBuilder& OnComplete(TFunction<void()> Function)
        {
            Tween.OnComplete = MoveTemp(Function);
            return *this;
        }

        /** Starts the tween: Apply gets the value each frame, From at once */
        FTweenHandle Bind(TFunction<void(ValueType)> Apply)
        {
            Tween.Apply = [Apply = MoveTemp(Apply), From = From, To = To](float Progress)
            {
                Apply(FTweenValues::Lerp(From, To, Progress));
            };
            return Tweens.Start(MoveTemp(Tween));
        }

    private: // Variables
        /** The tweens that start it */
        MTweens& Tweens;

        /** The start and end values */
        ValueType From;
        ValueType To;

        /** What is described so far */
        FTween Tween;
    };

public: // Functions
    /** Registers the subsystem with Types, which every world then makes */
    static void RegisterSubsystem(class MComponentRegistry& Types);

    /** Describes a tween from From to To over Duration seconds; Bind on the result starts it */
    template <typename ValueType>
    [[nodiscard]] TBuilder<ValueType> Create(ValueType From, ValueType To, float Duration)
    {
        return TBuilder<ValueType>(*this, From, To, Duration);
    }

    /** Stops the tween where it is, without calling its OnComplete */
    void Cancel(FTweenHandle Handle);

    /** Jumps the tween to its end value and calls its OnComplete */
    void Complete(FTweenHandle Handle);

    /** Holds the tween where it is, or lets it run again */
    void SetPaused(FTweenHandle Handle, bool bPaused);

    /** True while the tween runs or waits, paused or not */
    [[nodiscard]] bool IsActive(FTweenHandle Handle) const;

    /** Stops every tween tied to Entity, without calling their OnComplete */
    void CancelAll(MEntity Entity);

    /** How many tweens run or wait */
    [[nodiscard]] int32 GetActiveCount() const;

    /** Moves every tween on by DeltaTime seconds of game time */
    void OnUpdate(MWorld& World, float DeltaTime) override;

private:
    /** Starts Tween and returns its handle */
    FTweenHandle Start(FTween Tween);

    /** The eased progress of Tween at the time's progress Alpha of its pass */
    [[nodiscard]] static float GetProgress(const FTween& Tween, float Alpha);

    /** Moves Tween on by DeltaTime and shows its value. True when it reached its end */
    [[nodiscard]] static bool Advance(FTween& Tween, float DeltaTime);

    /** The tween with Id that has not ended, or null */
    [[nodiscard]] FTween* FindTween(uint64 Id) const;

    /** Removes the ended tweens, unless an update runs */
    void RemoveEnded();

private: // Variables
    /** The tweens, in the order they were started; each on its own, so a callback that starts one moves none */
    TArray<TUniquePtr<FTween>> Tweens;

    /** True while OnUpdate runs, when ended tweens stay until it is done */
    bool bUpdating = false;

    /** The number the next tween gets */
    uint64 NextId = 1;
};

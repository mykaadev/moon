#include "Animation/Animators/Libraries/LSequencePlaysLibrary.h"

#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"

// The time that a sequence passed in one step
struct FPassedTime final
{
public: // Functions
    /** How far after the start of the step it came to Moment; not set when it did not */
    [[nodiscard]] TOptional<float> Find(float Moment) const
    {
        const float At = LMathLibrary::Clamp(Moment, 0.0f, Length);
        const float Away = bBackwards ? Before - At : At - Before;
        if (Away >= 0.0f)
        {
            // The end of a step belongs to the next one, except for the end of the sequence
            return bWraps || Away < Seconds || (bEnds && Away <= Seconds) ? TOptional<float>(Away) : TOptional<float>();
        }
        return bWraps && (bWholeRound || Away + Length < Seconds) ? TOptional<float>(Away + Length) : TOptional<float>();
    }

public: // Variables
    /** Where it was */
    float Before = 0.0f;

    /** How long the step was, not negative */
    float Seconds = 0.0f;

    /** How long a round is */
    float Length = 0.0f;

    /** True when it plays backwards */
    bool bBackwards = false;

    /** True when a round ended and the next one began */
    bool bWraps = false;

    /** True when it passed all of the sequence */
    bool bWholeRound = false;

    /** True when it stopped at the end */
    bool bEnds = false;
};

FSequencePlay LSequencePlaysLibrary::Start(const FAnimationSequence& Sequence, float Length, bool bBackwards)
{
    FSequencePlay Play;
    Play.Sequence = Sequence.Name;
    Play.bLoop = Sequence.bLoop;
    Play.Time = bBackwards ? Length : 0.0f;
    return Play;
}

void LSequencePlaysLibrary::Advance(FSequencePlay& Play, const FAnimationSequence& Sequence, float Length, float Seconds,
    const FAnimationNotifyRun& Run, const FFlipbook* Flipbook, TArray<FNotifyCall>& OutCalls)
{
    if (Seconds == 0.0f || Length <= 0.0f || Play.bDone)
    {
        return;
    }
    FPassedTime Passed;
    Passed.Length = Length;
    Passed.Before = LMathLibrary::Clamp(Play.Time, 0.0f, Length);
    Passed.Seconds = LMathLibrary::Abs(Seconds);
    Passed.bBackwards = Seconds < 0.0f;
    Passed.bWholeRound = Passed.Seconds >= Length;
    const float Left = Passed.bBackwards ? Passed.Before : Length - Passed.Before;
    const bool bOver = Passed.Seconds >= Left;
    Passed.bWraps = bOver && Play.bLoop;
    Passed.bEnds = bOver && !Play.bLoop;
    if (Passed.bWraps)
    {
        // What is left of the step after the rounds that it finished
        const float More = LMathLibrary::Floor((Passed.Seconds - Left) / Length);
        const float Beyond = LMathLibrary::Max(Passed.Seconds - Left - More * Length, 0.0f);
        Play.Time = Passed.bBackwards ? Length - Beyond : Beyond;
        Play.Rounds += 1 + static_cast<int32>(More);
    }
    else
    {
        Play.Time = LMathLibrary::Clamp(Passed.Before + Seconds, 0.0f, Length);
        Play.bDone = Passed.bEnds;
    }

    // What happened, with when it did
    struct FDue final
    {
        float Away = 0.0f;
        int32 Place = 0;
        FNotifyCall Call;
    };
    TArray<FDue> Due;
    const auto Add = [&Due, &Run](float Away, const FAnimationNotify* Notify, ENotifyMoment Moment, FStringView Event)
    {
        FDue& Added = Due.Emplace();
        Added.Away = Away;
        Added.Place = Due.Num();
        Added.Call.Notify = Notify;
        Added.Call.Event = FString(Event);
        Added.Call.Moment = Moment;
        Added.Call.Run = Run;
    };
    for (int32 Index = 0; Index < Sequence.Notifies.Num(); ++Index)
    {
        const FSequenceNotify& Notify = Sequence.Notifies[Index];
        const FAnimationNotify* const Value = Notify.Value.Get();
        if (Value == nullptr)
        {
            continue;
        }
        if (Notify.Length <= 0.0f)
        {
            if (const TOptional<float> Away = Passed.Find(Notify.Start); Away.IsSet())
            {
                Add(*Away, Value, ENotifyMoment::Begin, {});
            }
            continue;
        }

        // A range starts at the end that the play comes to first
        const float Last = LMathLibrary::Min(Notify.Start + Notify.Length, Length);
        const TOptional<float> Starts = Passed.Find(Passed.bBackwards ? Last : Notify.Start);
        const TOptional<float> Ends = Passed.Find(Passed.bBackwards ? Notify.Start : Last);
        const bool bInside = !Play.bDone && Play.Time >= Notify.Start && Play.Time < Last;
        const bool bWasOpen = Play.Open.Contains(Index);
        if (bWasOpen && (!bInside || Starts.IsSet()))
        {
            Add(Ends.IsSet() ? *Ends : 0.0f, Value, ENotifyMoment::End, {});
            Play.Open.Remove(Index);
        }
        else if (bWasOpen)
        {
            Add(Passed.Seconds, Value, ENotifyMoment::Tick, {});
        }
        if (Starts.IsSet() || (bInside && !bWasOpen))
        {
            const float From = Starts.IsSet() ? *Starts : 0.0f;
            Add(From, Value, ENotifyMoment::Begin, {});
            if (bInside)
            {
                Play.Open.Add(Index);
            }
            else
            {
                Add(LMathLibrary::Max(From, Ends.IsSet() ? *Ends : From), Value, ENotifyMoment::End, {});
            }
        }
    }
    const int32 Steps = Flipbook != nullptr && Flipbook->Frames.ContainsByPredicate([](const FFlipbookFrame& Frame) { return !Frame.Event.IsEmpty(); })
        ? LFlipbooksLibrary::GetStepCount(*Flipbook)
        : 0;
    for (int32 Step = 0; Step < Steps; ++Step)
    {
        const FStringView Event = LFlipbooksLibrary::GetEventAtStep(*Flipbook, Step);
        const TOptional<float> Away = Event.IsEmpty() ? TOptional<float>() : Passed.Find(Length * static_cast<float>(Step) / static_cast<float>(Steps));
        if (Away.IsSet())
        {
            Add(*Away, nullptr, ENotifyMoment::Begin, Event);
        }
    }
    Due.Sort([](const FDue& Left, const FDue& Right)
    {
        return Left.Away != Right.Away ? Left.Away < Right.Away : Left.Place < Right.Place;
    });
    for (FDue& Each : Due)
    {
        OutCalls.Add(MoveTemp(Each.Call));
    }
}

void LSequencePlaysLibrary::Close(FSequencePlay& Play, const FAnimationSequence* Sequence, const FAnimationNotifyRun& Run, TArray<FNotifyCall>& OutCalls)
{
    for (const int32 Index : Play.Open)
    {
        // The set may have changed since the range began
        const FAnimationNotify* const Notify = Sequence != nullptr && Sequence->Notifies.IsValidIndex(Index) ? Sequence->Notifies[Index].Value.Get() : nullptr;
        if (Notify != nullptr)
        {
            FNotifyCall& Call = OutCalls.Emplace();
            Call.Notify = Notify;
            Call.Moment = ENotifyMoment::End;
            Call.Run = Run;
        }
    }
    Play.Open.Clear();
}

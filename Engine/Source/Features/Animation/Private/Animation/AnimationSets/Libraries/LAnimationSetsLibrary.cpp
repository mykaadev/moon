#include "Animation/AnimationSets/Libraries/LAnimationSetsLibrary.h"

#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"

const FAnimationSequence* LAnimationSetsLibrary::FindSequence(const FAnimationSet& Set, FStringView Name)
{
    return Set.Sequences.FindByPredicate([Name](const FAnimationSequence& Sequence)
    {
        return Sequence.Name == Name;
    });
}

int32 LAnimationSetsLibrary::FindDirection(const FAnimationSequence& Sequence, FVector2 Facing, int32 Now)
{
    const int32 Count = LMathLibrary::Max(Sequence.Directions, 1);
    const int32 Current = LMathLibrary::Clamp(Now, 0, Count - 1);
    if (Count == 1 || Facing.Length() < 0.0001f)
    {
        return Current;
    }

    // In directions from the first one, from 0 up to Count
    const float Turns = (LMathLibrary::Atan2(Facing.Y, Facing.X) - LMathLibrary::DegreesToRadians(Sequence.FirstAngle)) / (2.0f * LMathLibrary::Pi);
    const float Place = (Turns - LMathLibrary::Floor(Turns)) * static_cast<float>(Count);

    // A walk along the border between two directions does not flicker
    float Away = LMathLibrary::Abs(Place - static_cast<float>(Current));
    Away = LMathLibrary::Min(Away, static_cast<float>(Count) - Away);
    return Away <= 0.501f ? Current : static_cast<int32>(LMathLibrary::Floor(Place + 0.5f)) % Count;
}

const FSequencePicture* LAnimationSetsLibrary::FindPicture(const FAnimationSequence& Sequence, FStringView Layer, int32 Direction)
{
    const FSequencePicture* Best = nullptr;
    int32 BestAway = 0;
    for (const FSequencePicture& Picture : Sequence.Pictures)
    {
        if (Picture.Layer != Layer || !Picture.Flipbook.IsValid())
        {
            continue;
        }
        const int32 Apart = LMathLibrary::Abs(Picture.Direction - Direction);
        const int32 Away = LMathLibrary::Min(Apart, LMathLibrary::Abs(Sequence.Directions - Apart));
        if (Best == nullptr || Away < BestAway)
        {
            Best = &Picture;
            BestAway = Away;
        }
    }
    return Best;
}

FStringView LAnimationSetsLibrary::GetLayerKey(const FAnimationSet& Set, FStringView Layer)
{
    return !Set.Layers.IsEmpty() && Set.Layers[0] == Layer ? FStringView() : Layer;
}

int32 LAnimationSetsLibrary::GetPart(const FAnimationSet& Set, FStringView Layer, const FSequencePicture* Picture)
{
    // Layers take the even numbers, and what moved past one takes the odd number behind it
    const int32 Place = LMathLibrary::Max(Set.Layers.IndexOfByPredicate([Layer](const FString& Name) { return Name == Layer; }), 0);
    const int32 Order = Picture != nullptr ? Picture->Order : 0;
    return (Place + Order) * 2 + (Order > 0 ? 1 : 0) - (Order < 0 ? 1 : 0);
}

TArray<FString> LAnimationSetsLibrary::GetLayerKeys(const FAnimationSet& Set)
{
    TArray<FString> Keys;
    Keys.Add(FString());
    for (int32 Index = 1; Index < Set.Layers.Num(); ++Index)
    {
        Keys.Add(Set.Layers[Index]);
    }
    return Keys;
}

float LAnimationSetsLibrary::GetLength(const FFlipbook& Flipbook)
{
    return static_cast<float>(LFlipbooksLibrary::GetStepCount(Flipbook)) / LMathLibrary::Max(Flipbook.FramesPerSecond, 0.001f);
}

int32 LAnimationSetsLibrary::GetFrameAt(const FFlipbook& Flipbook, float Share)
{
    // A little more than the share, so a time on the border shows the frame that starts there
    const int32 Count = LFlipbooksLibrary::GetStepCount(Flipbook);
    const int32 Step = static_cast<int32>(LMathLibrary::Floor(Share * static_cast<float>(Count) + 0.001f));
    return LFlipbooksLibrary::GetFrameAtStep(Flipbook, LMathLibrary::Clamp(Step, 0, LMathLibrary::Max(Count - 1, 0)));
}

FAnimationSet LAnimationSetsLibrary::Merge(const FAnimationSet& Base, const FAnimationSet& Own)
{
    FAnimationSet Merged = Base;
    Merged.Base = Own.Base;
    Merged.Model = Own.Model.IsValid() ? Own.Model : Base.Model;
    if (!Own.Layers.IsEmpty())
    {
        Merged.Layers = Own.Layers;
    }
    for (const FAnimationSequence& Sequence : Own.Sequences)
    {
        FAnimationSequence* const Inherited = Merged.Sequences.FindByPredicate([&Sequence](const FAnimationSequence& Other)
        {
            return Other.Name == Sequence.Name;
        });
        if (Inherited == nullptr)
        {
            Merged.Sequences.Add(Sequence);
            continue;
        }

        // Pictures stand for each other only when both sequences have the same directions
        FAnimationSequence Result = Sequence;
        if (Inherited->Directions == Sequence.Directions)
        {
            for (const FSequencePicture& Picture : Inherited->Pictures)
            {
                const bool bReplaced = Sequence.Pictures.ContainsByPredicate([&Picture](const FSequencePicture& Other)
                {
                    return Other.Layer == Picture.Layer && Other.Direction == Picture.Direction;
                });
                if (!bReplaced)
                {
                    Result.Pictures.Add(Picture);
                }
            }
        }
        if (Sequence.Clip.IsEmpty())
        {
            Result.Clip = Inherited->Clip;
            Result.Model = Inherited->Model;
        }
        if (Sequence.Notifies.IsEmpty())
        {
            Result.Notifies = Inherited->Notifies;
        }
        *Inherited = MoveTemp(Result);
    }
    return Merged;
}

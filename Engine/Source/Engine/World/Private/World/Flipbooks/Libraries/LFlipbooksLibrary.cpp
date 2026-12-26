#include "World/Flipbooks/Libraries/LFlipbooksLibrary.h"

#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Reflection/Libraries/LReflectionLibrary.h"

int32 LFlipbooksLibrary::GetLength(const FFlipbook& Flipbook)
{
    int32 Length = 0;
    for (const FFlipbookFrame& Frame : Flipbook.Frames)
    {
        Length += LMathLibrary::Max(Frame.Length, 1);
    }
    return Length;
}

int32 LFlipbooksLibrary::GetStepCount(const FFlipbook& Flipbook)
{
    // On the way back, the last and the first step do not show twice
    const int32 Length = GetLength(Flipbook);
    return Flipbook.Play == EFlipbookPlay::PingPong ? LMathLibrary::Max(Length * 2 - 2, LMathLibrary::Min(Length, 1)) : Length;
}

int32 LFlipbooksLibrary::GetStepAt(const FFlipbook& Flipbook, float Seconds)
{
    return static_cast<int32>(LMathLibrary::Floor(LMathLibrary::Max(Seconds, 0.0f) * Flipbook.FramesPerSecond));
}

int32 LFlipbooksLibrary::GetPlaceAtStep(const FFlipbook& Flipbook, int32 Step)
{
    const int32 Count = GetStepCount(Flipbook);
    if (Count == 0)
    {
        return IndexNone;
    }
    const int32 Length = GetLength(Flipbook);
    int32 Due = Flipbook.bLoop ? Step % Count : LMathLibrary::Min(Step, Count - 1);
    Due = Due >= Length ? Count - Due : Due;
    return Flipbook.Play == EFlipbookPlay::Reverse ? Length - 1 - Due : Due;
}

int32 LFlipbooksLibrary::GetFrameAtStep(const FFlipbook& Flipbook, int32 Step)
{
    int32 Due = GetPlaceAtStep(Flipbook, Step);
    for (int32 Index = 0; Index < Flipbook.Frames.Num(); ++Index)
    {
        Due -= LMathLibrary::Max(Flipbook.Frames[Index].Length, 1);
        if (Due < 0)
        {
            return Index;
        }
    }
    return Flipbook.Frames.Num() - 1;
}

int32 LFlipbooksLibrary::GetFrameAt(const FFlipbook& Flipbook, float Seconds)
{
    return GetFrameAtStep(Flipbook, GetStepAt(Flipbook, Seconds));
}

FStringView LFlipbooksLibrary::GetEventAtStep(const FFlipbook& Flipbook, int32 Step)
{
    const int32 Count = GetStepCount(Flipbook);
    if (Count == 0 || (!Flipbook.bLoop && Step >= Count))
    {
        return {};
    }

    // A frame starts where the step before shows another one, or where the loop starts again
    const int32 Frame = GetFrameAtStep(Flipbook, Step);
    const bool bStarts = Step % Count == 0 || GetFrameAtStep(Flipbook, Step - 1) != Frame;
    return bStarts ? FStringView(Flipbook.Frames[Frame].Event) : FStringView();
}

TResult<FFlipbook> LFlipbooksLibrary::Parse(FStringView Text, FStringView FileName)
{
    FFlipbook Flipbook;
    if (const TResult<void> Read = LPropertyTextLibrary::Read(LReflectionLibrary::GetStruct<FFlipbook>(), &Flipbook, Text, "Flipbook"); Read.IsError())
    {
        return MakeError("{}: {}", FileName, Read.GetError().Message);
    }
    return Flipbook;
}

FString LFlipbooksLibrary::Write(const FFlipbook& Flipbook, FStringView Comment)
{
    return FString::Format("{}[Flipbook]\n{}", Comment, LPropertyTextLibrary::Write(LReflectionLibrary::GetStruct<FFlipbook>(), &Flipbook, false, "Flipbook"));
}

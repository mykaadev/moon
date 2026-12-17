#include "Flipbooks/Library/FFlipbooks.h"

#include "Reflection/Library/FPropertyText.h"
#include "Reflection/Library/FReflection.h"

int32 FFlipbooks::GetFrameAt(const FFlipbook& Flipbook, float Seconds)
{
    const int32 Count = FMath::Max(Flipbook.FrameCount, 1);
    const int32 Played = static_cast<int32>(FMath::Floor(FMath::Max(Seconds, 0.0f) * Flipbook.FramesPerSecond));
    return Flipbook.bLoop ? Played % Count : FMath::Min(Played, Count - 1);
}

FVector2 FFlipbooks::GetFramePosition(const FFlipbook& Flipbook, int32 Frame)
{
    const int32 Columns = FMath::Max(Flipbook.Columns, 1);
    const int32 OnSheet = Flipbook.FirstFrame + Frame;
    return FVector2(static_cast<float>(OnSheet % Columns) * Flipbook.FrameSize.X,
        static_cast<float>(OnSheet / Columns) * Flipbook.FrameSize.Y);
}

TResult<FFlipbook> FFlipbooks::Parse(FStringView Text, FStringView FileName)
{
    FFlipbook Flipbook;
    if (const TResult<void> Read = FPropertyText::Read(FReflection::GetStruct<FFlipbook>(), &Flipbook, Text, "Flipbook"); Read.IsError())
    {
        return MakeError("{}: {}", FileName, Read.GetError().Message);
    }
    return Flipbook;
}

#pragma once

#include "Core/CoreMinimal.h"
#include "World/Flipbooks/Types/FFlipbook.h"

// The arithmetic of flipbooks: which frame is due. A step is one frame at the flipbook's rate
class LFlipbooksLibrary final
{
public: // Functions
    LFlipbooksLibrary() = delete;

    /** How many steps it has before it starts again */
    [[nodiscard]] static int32 GetStepCount(const FFlipbook& Flipbook);

    /** The step due after Seconds of play, which keeps counting up in a loop */
    [[nodiscard]] static int32 GetStepAt(const FFlipbook& Flipbook, float Seconds);

    /** Where Step is when the frames lie in a row, in steps from the first, or IndexNone without frames */
    [[nodiscard]] static int32 GetPlaceAtStep(const FFlipbook& Flipbook, int32 Step);

    /** The frame that shows at Step, by its place, or IndexNone without frames */
    [[nodiscard]] static int32 GetFrameAtStep(const FFlipbook& Flipbook, int32 Step);

    /** The frame due after Seconds of play, by its place, or IndexNone without frames */
    [[nodiscard]] static int32 GetFrameAt(const FFlipbook& Flipbook, float Seconds);

    /** The event that fires at Step; empty for none */
    [[nodiscard]] static FStringView GetEventAtStep(const FFlipbook& Flipbook, int32 Step);

    /** The length of every frame together, in steps */
    [[nodiscard]] static int32 GetLength(const FFlipbook& Flipbook);

    /** A flipbook from a .flipbook file's Text; FileName names it in errors */
    [[nodiscard]] static TResult<FFlipbook> Parse(FStringView Text, FStringView FileName);

    /** The text of a .flipbook file with Flipbook, under Comment */
    [[nodiscard]] static FString Write(const FFlipbook& Flipbook, FStringView Comment = {});
};

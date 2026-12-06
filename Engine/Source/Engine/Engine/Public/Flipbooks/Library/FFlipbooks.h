#pragma once

#include "CoreMinimal.h"
#include "Flipbooks/Data/FFlipbook.h"

// The arithmetic of flipbooks: which frame is due, and where a frame is on the sheet
class FFlipbooks final
{
public: // Functions
    FFlipbooks() = delete;

    /** The frame due after Seconds of play, from 0 to FrameCount - 1; a flipbook that does not loop stays on its last */
    [[nodiscard]] static int32 GetFrameAt(const FFlipbook& Flipbook, float Seconds);

    /** The top left corner of Frame on the sheet, in pixels */
    [[nodiscard]] static FVector2 GetFramePosition(const FFlipbook& Flipbook, int32 Frame);

    /** A flipbook from a .flipbook file's Text; FileName names it in errors */
    [[nodiscard]] static TResult<FFlipbook> Parse(FStringView Text, FStringView FileName);
};

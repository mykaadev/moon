#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIStyle.h"

// Makes the UI's look, and picks colors from it
class FUIStyles final
{
public: // Functions
    FUIStyles() = delete;

    /** The default look at Density, with Scale on top of the display scale */
    [[nodiscard]] static FUIStyle Make(EUIDensity Density = EUIDensity::Compact, float Scale = 1.0f);

    /** The sizes of Density */
    [[nodiscard]] static FUIMetrics GetMetrics(EUIDensity Density);

    /** Style's text color of Tone */
    [[nodiscard]] static FColor GetToneColor(const FUIStyle& Style, EUITone Tone);

    /** Style's fill and text colors of a chip or tag in Tone */
    [[nodiscard]] static FUIChipColors GetChipColors(const FUIStyle& Style, EUITone Tone);
};

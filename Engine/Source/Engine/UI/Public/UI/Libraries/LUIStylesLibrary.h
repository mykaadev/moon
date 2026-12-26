#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/FUIButtonColors.h"
#include "UI/Types/FUIChipColors.h"
#include "UI/Types/FUIStyle.h"

// Makes the UI's look, and picks colors from it
class LUIStylesLibrary final
{
public: // Functions
    LUIStylesLibrary() = delete;

    /** The default look, with Scale on top of the display scale */
    [[nodiscard]] static FUIStyle Make(float Scale = 1.0f);

    /** Style's text color of Tone */
    [[nodiscard]] static FColor GetToneColor(const FUIStyle& Style, EUITone Tone);

    /** Style's fill and text colors of a chip or tag in Tone */
    [[nodiscard]] static FUIChipColors GetChipColors(const FUIStyle& Style, EUITone Tone);

    /** The background color of Surface */
    [[nodiscard]] static FColor GetSurfaceColor(const FUIStyle& Style, EUISurface Surface);

    /** The fill, border and text colors of a button of the type Type */
    [[nodiscard]] static FUIButtonColors GetButtonColors(const FUIStyle& Style, EUIButton Type);

    /** Style's color of Hue */
    [[nodiscard]] static FColor GetHueColor(const FUIStyle& Style, EUIHue Hue);

    /** The icon that goes with a message of Tone */
    [[nodiscard]] static EUIIcon GetMessageIcon(EUITone Tone);

    /** The tone a notification of Type is shown in */
    [[nodiscard]] static EUITone GetNotifyTone(EUINotify Type);

    /** The user scales people can choose, in menu order, such as 1.25 */
    [[nodiscard]] static TArrayView<const float> GetScales();

public: // Variables
    /** The smallest user scale */
    static constexpr float MinScale = 0.5f;

    /** The largest user scale */
    static constexpr float MaxScale = 3.0f;

private: // Variables
    /** The user scales people can choose, in menu order */
    static constexpr float Scales[] = {1.0f, 1.25f, 1.5f};
};

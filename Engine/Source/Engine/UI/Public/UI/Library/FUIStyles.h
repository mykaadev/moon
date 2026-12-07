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

    /** The background color of Surface */
    [[nodiscard]] static FColor GetSurfaceColor(const FUIStyle& Style, EUISurface Surface);

    /** The fill, border and text colors of a button of the kind Kind */
    [[nodiscard]] static FUIButtonColors GetButtonColors(const FUIStyle& Style, EUIButton Kind);

    /** The icon that goes with a message of Tone */
    [[nodiscard]] static EUIIcon GetMessageIcon(EUITone Tone);

    /** The tone a notification of Kind is shown in */
    [[nodiscard]] static EUITone GetNotifyTone(EUINotify Kind);

    /** The densities people can choose, in menu order */
    [[nodiscard]] static TArrayView<const EUIDensity> GetDensities();

    /** The name of Density, as settings and menus write it, such as "Comfortable" */
    [[nodiscard]] static FStringView GetDensityName(EUIDensity Density);

    /** The density named Name, compared without regard to case; empty for an unknown name */
    [[nodiscard]] static TOptional<EUIDensity> FindDensity(FStringView Name);

    /** The user scales people can choose, in menu order, such as 1.25 */
    [[nodiscard]] static TArrayView<const float> GetScales();

public: // Variables
    /** The smallest user scale */
    static constexpr float MinScale = 0.5f;

    /** The largest user scale */
    static constexpr float MaxScale = 3.0f;

private: // Variables
    /** The densities people can choose, in menu order */
    static constexpr EUIDensity Densities[] = {EUIDensity::Compact, EUIDensity::Comfortable};

    /** The user scales people can choose, in menu order */
    static constexpr float Scales[] = {1.0f, 1.25f, 1.5f};
};

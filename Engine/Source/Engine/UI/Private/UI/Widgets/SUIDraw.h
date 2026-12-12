#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIChipColors.h"
#include "UI/Data/FUIStyle.h"
#include "UI/UITypes.h"

#include <imgui.h>

// What a menu row shows in its mark column
enum class EUIMenuMark : uint8
{
    None,
    Check, // An open panel, or an option that is on
    Dot,   // The current choice among several, such as the layout
};

// Drawing steps that several widgets share
class SUIDraw final
{
public: // Functions
    SUIDraw() = delete;

    /** Draws a button of Type with Label (which may start with an icon) and Size in pixels (0 fits the label) */
    [[nodiscard]] static bool StyledButton(FStringView Label, EUIButton Type, FVector2 Size);

    /** Draws a chip: Text in small semibold type on a filled box. A Rounding of 0.5 or less is a share of the height; more is pixels */
    static void Chip(FStringView Text, const FUIChipColors& Colors, float Rounding);

    /**
     * Draws a menu row: an accent mark column, the title, an optional purple badge after it, and a quiet note on the
     * right. Returns true when it is chosen
     */
    [[nodiscard]] static bool MenuRow(FStringView Id, EUIMenuMark Mark, FStringView Title, FStringView Note, bool bEnabled,
        EUITone Tone = EUITone::Normal, FStringView Badge = {});

    /** Draws a group label in a menu: small capitals, always shown */
    static void MenuSection(FStringView Text);

    /** Draws Text with the given color, without a new line */
    static void ColoredText(FStringView Text, FColor Color);
};

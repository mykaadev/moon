#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/FUIChipColors.h"
#include "UI/Types/FUIStyle.h"
#include "UI/Types/UITypes.h"

#include <imgui.h>

// What a menu row shows in its mark column
enum class EUIMenuMark : uint8
{
    None,
    Check, // An open panel, or an option that is on
    Dot,   // The current choice among several, such as the layout
};

// Drawing steps that several widgets share
class LUIDrawLibrary final
{
public: // Functions
    LUIDrawLibrary() = delete;

    /** Draws a button of Type with Label and Size in pixels (0 fits the label) */
    [[nodiscard]] static bool StyledButton(FStringView Label, EUIButton Type, FVector2 Size);

    /** Draws a chip: Text in small semibold on a filled box */
    static void Chip(FStringView Text, const FUIChipColors& Colors, float Rounding);

    /** Draws a menu row: mark column, title, optional badge and right note; true when chosen */
    [[nodiscard]] static bool MenuRow(FStringView Id, EUIMenuMark Mark, FStringView Title, FStringView Note, bool bEnabled,
        EUITone Tone = EUITone::Normal, FStringView Badge = {});

    /** The height of every menu row, in pixels */
    [[nodiscard]] static float GetMenuRowHeight();

    /** The height of a table row, Height pixels before scaling or 0 for the usual one; a field fits in it */
    [[nodiscard]] static float GetTableRowHeight(float Height = 0.0f);

    /** Draws a group label in a menu: small capitals, always shown */
    static void MenuSection(FStringView Text);

    /** Draws Text with the given color, without a new line */
    static void ColoredText(FStringView Text, FColor Color);
};

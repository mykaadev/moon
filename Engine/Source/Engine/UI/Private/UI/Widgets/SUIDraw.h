#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIStyle.h"
#include "UI/UITypes.h"

#include <imgui.h>

// The characters of a text field, with room for the closing zero
using FUITextBuffer = TStaticArray<char, 1024>;

// The colors of a button of each kind
struct FUIButtonColors final
{
    /** The fill at rest */
    FColor Fill;

    /** The fill under the mouse */
    FColor Hovered;

    /** The fill while held down */
    FColor Pressed;

    /** The outline */
    FColor Border;

    /** The label */
    FColor Text;
};

// What a menu row shows in its mark column
enum class EUIMenuMark : uint8
{
    None,
    Check, // An open panel, or an option that is on
    Dot,   // The current choice among several, such as the layout
};

// Colors, sizes and drawing steps that several widgets share
class SUIDraw final
{
public: // Functions
    SUIDraw() = delete;

    /** The key that Name names in a shortcut, such as "K", "7", "F2", "Del" or "Esc", or ImGuiKey_None */
    [[nodiscard]] static ImGuiKey FindKey(FStringView Name);

    /** The background color of a surface */
    [[nodiscard]] static FColor SurfaceColor(const FUIColors& Colors, EUISurface Surface);

    /** The fill, border and text colors of a button of the kind Kind */
    [[nodiscard]] static FUIButtonColors GetButtonColors(EUIButton Kind);

    /** The icon that goes with a message of Tone */
    [[nodiscard]] static EUIIcon MessageIcon(EUITone Tone);

    /** Text in a buffer that ImGui's text fields edit, cut to the buffer's length */
    [[nodiscard]] static FUITextBuffer ToTextBuffer(FStringView Text);

    /** Draws a button of Kind with Label (which may start with an icon) and Size in pixels (0 fits the label) */
    [[nodiscard]] static bool StyledButton(FStringView Label, EUIButton Kind, FVector2 Size);

    /** Draws a chip: Text in small semibold type on a filled box. A Rounding of 0.5 or less is a share of the height; more is pixels */
    static void Chip(FStringView Text, const FUIChipColors& Colors, float Rounding);

    /** Draws a menu row: an accent mark column, the title, and a quiet note on the right. Returns true when it is chosen */
    [[nodiscard]] static bool MenuRow(FStringView Id, EUIMenuMark Mark, FStringView Title, FStringView Note, bool bEnabled, EUITone Tone = EUITone::Normal);

    /** Draws a group label in a menu: small capitals, always shown */
    static void MenuSection(FStringView Text);

    /** Draws Text with the given color, without a new line */
    static void ColoredText(FStringView Text, FColor Color);
};

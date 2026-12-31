#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/FUIChipColors.h"
#include "UI/Types/FUIMenuRow.h"
#include "UI/Types/FUIStyle.h"
#include "UI/Types/UITypes.h"

#include <imgui.h>

// Drawing steps that several widgets share
class LUIDrawLibrary final
{
public: // Functions
    LUIDrawLibrary() = delete;

    /** Draws a button of Type with Label and Size in pixels (0 fits the label) */
    [[nodiscard]] static bool StyledButton(FStringView Label, EUIButton Type, FVector2 Size);

    /** Draws a chip: Text in small semibold on a filled box */
    static void Chip(FStringView Text, const FUIChipColors& Colors, float Rounding);

    /** Draws a menu row; true when chosen */
    [[nodiscard]] static bool MenuRow(const FUIMenuRow& Row);

    /** Draws the row Label of a menu that opens another one; true while that is open, to fill it and end it with ImGui::EndMenu */
    [[nodiscard]] static bool BeginSubmenu(FStringView Label, bool bEnabled);

    /** The height of every menu row, in pixels */
    [[nodiscard]] static float GetMenuRowHeight();

    /** The height of a table row, Height pixels before scaling or 0 for the usual one; a field fits in it */
    [[nodiscard]] static float GetTableRowHeight(float Height = 0.0f);

    /** Draws Text with the given color, without a new line */
    static void ColoredText(FStringView Text, FColor Color);

private:
    /** The width that Row needs, in pixels */
    [[nodiscard]] static float GetMenuRowWidth(const FUIMenuRow& Row);

    /** Draws what Row shows from Start to Right */
    static void DrawMenuRow(ImDrawList& DrawList, const FUIMenuRow& Row, ImVec2 Start, float Right);
};

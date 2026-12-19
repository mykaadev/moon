#pragma once

#include "CoreMinimal.h"
#include "Properties/PropertiesTypes.h"
#include "UI/Data/FUIDrop.h"
#include "UI/UITypes.h"

// Draws a reflected struct's properties as rows under category headers
class SPropertyGrid final
{
public: // Functions
    SPropertyGrid() = delete;

    /** Draws Struct's properties in Object as a properties table named Id; true when a value changed */
    [[nodiscard]] static bool Draw(FStringView Id, const FStructInfo& Struct, void* Object,
        const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit = {});

    /** Draws a value's field, Width pixels wide; true when it changed */
    [[nodiscard]] static bool DrawValue(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
        const FPropertyEditFunction& OnBeforeEdit);

private:
    /** The room before a row's label: 12 px for each level */
    [[nodiscard]] static float GetIndent(const FPropertyRowView& Row);

    /** The ids of the struct rows folded shut, for the whole run */
    [[nodiscard]] static TSet<FString>& GetFoldedRows();

    /** Draws a row's label with its tooltip; true when its menu changed the list */
    static bool DrawLabel(const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws a read-only value behind a lock, tagged when it is never saved */
    static void DrawReadOnly(const FPropertyRowView& Row);

    /** Draws the button for values the edited entities differ in */
    static void DrawMixed(const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** Draws a value row: its field, and the reset arrow when it differs; true when it changed */
    [[nodiscard]] static bool DrawValueRow(
        const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws a list row; true when the list changed */
    [[nodiscard]] static bool DrawListRow(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);


    /** Draws a float field, a slider when limited on both sides */
    [[nodiscard]] static bool DrawFloat(const FPropertyRowView& Row, float Width, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws a value picked from a menu, such as an enum or asset: its name and its menu on click */
    [[nodiscard]] static bool DrawChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
        const FPropertyEditFunction& OnBeforeEdit);

    /** Draws Show in Content Browser beside the asset field Row */
    static void DrawBrowseButton(const struct FPropertyRowView& Row, const struct FPropertyGridContext& Context);

    /** Draws an element row's right-click menu to remove or move it; true when the list changed */
    static bool DrawElementMenu(FStringView MenuId, const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws Count numbers side by side, each with its axis's color; true when one changed */
    [[nodiscard]] static bool DrawNumbers(FStringView Id, float* Values, int32 Count, float Speed, FStringView Unit,
        const FPropertyInfo& Property, float Width);
};

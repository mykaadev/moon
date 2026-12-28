#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "UI/Types/FUIDrop.h"
#include "UI/Types/UITypes.h"

// Draws a reflected struct's properties as rows under category headers
class WPropertyGridWidget final
{
public: // Functions
    WPropertyGridWidget() = delete;

    /** Draws Struct's properties in Object as a properties table named Id; true when a value changed */
    [[nodiscard]] static bool Draw(FStringView Id, const FStructInfo& Struct, void* Object,
        const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit = {});

    /** Draws Rows, one value each, as a properties table named Id; true when a value changed */
    [[nodiscard]] static bool DrawRows(FStringView Id, TArrayView<const FPropertyRowView> Rows, const FPropertyGridContext& Context);

    /** Draws a value's field, Width pixels wide; true when it changed */
    [[nodiscard]] static bool DrawValue(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
        const FPropertyEditFunction& OnBeforeEdit);

private:
    /** The room before a row's label: 12 px for each level */
    [[nodiscard]] static float GetIndent(const FPropertyRowView& Row);

    /** The ids of the rows folded shut, for the whole run */
    [[nodiscard]] static TSet<FString>& GetFoldedRows();

    /** The ids of the More rows that are open, for the whole run */
    [[nodiscard]] static TSet<FString>& GetOpenedRows();

    /** Draws the button that shows or hides the advanced properties */
    static void DrawMore(const FPropertyRowView& Row);

    /** True when Row can fold the rows under it, and has */
    [[nodiscard]] static bool IsFolded(const FPropertyRowView& Row);

    /** Draws the cells of a row; true when a value changed */
    [[nodiscard]] static bool DrawRow(
        const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit);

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

    /** True when Enter ended the field just drawn, and the value it shows is new to others edited together with it */
    [[nodiscard]] static bool WasSetForOthers(const FPropertyRowView& Row);

    /** Draws a float field, a slider when limited on both sides */
    [[nodiscard]] static bool DrawFloat(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws a text field; true when the text changed */
    [[nodiscard]] static bool DrawText(const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws a text field with a menu of texts to take instead; true when the text changed */
    [[nodiscard]] static bool DrawSuggested(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
        const FPropertyEditFunction& OnBeforeEdit);

    /** Draws a value picked from a menu, such as an enum or asset: its name and its menu on click */
    [[nodiscard]] static bool DrawChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
        const FPropertyEditFunction& OnBeforeEdit);

    /** Gives what a field in a narrow place says: Hint for no value, and a property without its component */
    static void ShortenLabel(struct FPropertyPickerView& Picker, FStringView Hint);

    /** Draws Show in Content Browser beside the asset field Row */
    static void DrawBrowseButton(const struct FPropertyRowView& Row, const struct FPropertyGridContext& Context);

    /** Draws an element row's right-click menu to remove or move it; true when the list changed */
    static bool DrawElementMenu(FStringView MenuId, const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws the Count numbers of Row side by side, each with its axis's color, and tells OutEntered which one Enter set for
        others; true when one changed or was set */
    [[nodiscard]] static bool DrawNumbers(const FPropertyRowView& Row, float* Values, int32 Count, float Speed, FStringView Unit,
        float Width, int32& OutEntered);

    /** OnBeforeEdit, told that Enter set the number Entered */
    [[nodiscard]] static FPropertyEditFunction NameEntered(const FPropertyEditFunction& OnBeforeEdit, int32 Entered);
};

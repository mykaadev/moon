#pragma once

#include "CoreMinimal.h"
#include "Properties/PropertiesTypes.h"
#include "UI/Data/FUIDrop.h"
#include "UI/UITypes.h"

// Draws the properties of a reflected struct as rows of labels and fields under category
// headers, with a mark and a reset arrow on each value that differs from its default.
// OnBeforeEdit hears of each change before it is written, so undo can keep the old state
//
//     FPropertyGridContext Context;
//     Context.Assets = &Assets;
//     Context.World = &World;
//     if (SPropertyGrid::Draw("Sprite", FReflection::GetStruct<FSpriteComponent>(), &Sprite, Context)) { ... }
class SPropertyGrid final
{
public: // Functions
    SPropertyGrid() = delete;

    /** Draws Struct's properties in Object as a properties table named Id; true when a value changed */
    [[nodiscard]] static bool Draw(FStringView Id, const FStructInfo& Struct, void* Object,
        const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit = {});

private:
    /** Draws a row's label with its tooltip and an element's right-click menu; true when that menu changed the list */
    static bool DrawLabel(const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws a read-only value behind a lock, tagged when it is never saved */
    static void DrawReadOnly(const FPropertyRowView& Row);

    /** Draws the button that stands for values the entities edited together differ in; a click reveals the field */
    static void DrawMixed(const FPropertyRowView& Row, const FPropertyGridContext& Context);

    /** Draws a value row: its field, and the reset arrow when it differs; true when it changed */
    [[nodiscard]] static bool DrawValueRow(
        const FPropertyRowView& Row, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws a list row: its count, the add button, and the reset arrow when it differs; true when the list changed */
    [[nodiscard]] static bool DrawListRow(const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws a value's field, Width pixels wide; true when it changed */
    [[nodiscard]] static bool DrawValue(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
        const FPropertyEditFunction& OnBeforeEdit);

    /** Draws a float field, a slider with the number beside it when limited on both sides; true when it changed */
    [[nodiscard]] static bool DrawFloat(const FPropertyRowView& Row, float Width, const FPropertyEditFunction& OnBeforeEdit);

    /** A value picked from a menu, such as an enum, an asset, an entity or a mesh's part: its name, and its menu when clicked */
    [[nodiscard]] static bool DrawChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width,
        const FPropertyEditFunction& OnBeforeEdit);

    /** Draws Browse to Asset beside the asset field Row, unavailable while the field names no asset that exists */
    static void DrawBrowseButton(const struct FPropertyRowView& Row, const struct FPropertyGridContext& Context);

    /**
     * Draws the right-click menu of an element row, MenuId, while it is open: remove the element, or move it up or
     * down; true when the list changed
     */
    static bool DrawElementMenu(FStringView MenuId, const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws Count numbers side by side, each with its axis's color; true when one changed */
    [[nodiscard]] static bool DrawNumbers(FStringView Id, float* Values, int32 Count, float Speed, FStringView Unit,
        const FPropertyInfo& Property, float Width);

    /**
     * Draws a field-like button with Icon in IconColor, or Thumbnail when given, and Label, pink when bMissing; while bWelcome,
     * outlined as a target for a dragged asset, with what is let go on it in OutDrop. True when clicked
     */
    [[nodiscard]] static bool DrawPicker(FStringView Id, EUIIcon Icon, FColor IconColor, FStringView Label, bool bMissing, float Width,
        const FAssetThumbnailView* Thumbnail, bool bWelcome, FUIDrop& OutDrop);

    /** Draws an asset picker's menu as rows with pictures, inside the open popup; the index picked in this frame, or IndexNone */
    [[nodiscard]] static int32 DrawAssetMenu(FStringView Id, const FPropertyPickerView& Picker);
};

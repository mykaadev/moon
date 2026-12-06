#pragma once

#include "Common/CommonTypes.h"
#include "CoreMinimal.h"
#include "UI/UITypes.h"

// Draws the properties of a reflected struct as rows of labels and fields, grouped by their
// Category under small headers. A dot before a label marks a value that differs from its
// default, and the arrow at the row's end sets it back. Numbers and vectors are fields, with
// the axes' colors on their edges; a number limited on both sides is a slider; a rotation
// shows roll, pitch and yaw; an enum, an asset or an entity opens a menu; a color is a
// swatch with its "#RRGGBBAA" text. A read-only value shows behind a lock, with "not saved"
// when it is transient. Structs inside show their own properties, indented. OnBeforeEdit hears
// of each change before it is written, so the state from before can be kept for undo. It only
// draws: FProperties lays out the rows and makes every change
//
//     if (SPropertyGrid::Draw("Sprite", FReflection::GetStruct<FSpriteComponent>(), &Sprite, {.Assets = &Assets, .World = &World})) { ... }
class SPropertyGrid final
{
public: // Functions
    SPropertyGrid() = delete;

    /** Draws Struct's properties in Object as a properties table named Id; true when a value changed */
    [[nodiscard]] static bool Draw(FStringView Id, const FStructInfo& Struct, void* Object, const FPropertyGridContext& Context, const FPropertyEditFunction& OnBeforeEdit = {});

private:
    /** Draws a value's field, Width pixels wide; true when it changed */
    [[nodiscard]] static bool DrawValue(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width, const FPropertyEditFunction& OnBeforeEdit);

    /** A value picked from a menu, such as an enum, an asset, an entity or a mesh's part: its name, and its menu when clicked */
    [[nodiscard]] static bool DrawChoices(const FPropertyRowView& Row, const FPropertyGridContext& Context, float Width, const TFunction<void()>& BeforeWrite);

    /** Draws the right-click menu of an element row, MenuId, while it is open: remove the element, or move it up or down; true when the list changed */
    static bool DrawElementMenu(FStringView MenuId, const FPropertyRowView& Row, const FPropertyEditFunction& OnBeforeEdit);

    /** Draws Count numbers side by side, each with its axis's color; true when one changed */
    [[nodiscard]] static bool DrawNumbers(FStringView Id, float* Values, int32 Count, float Speed, FStringView Unit, const FPropertyInfo& Property, float Width);

    /** Draws a field-like button with Icon, or Thumbnail when given, and Label, pink when bMissing; while bWelcome, outlined as a target for a dragged asset, with what is let go on it in OutDrop. True when clicked */
    [[nodiscard]] static bool DrawPicker(FStringView Id, EUIIcon Icon, FStringView Label, bool bMissing, float Width, const FAssetThumbnailView* Thumbnail, bool bWelcome, FUIDrop& OutDrop);

    /** Draws an asset picker's menu as rows with pictures, inside the open popup; the index picked in this frame, or IndexNone */
    [[nodiscard]] static int32 DrawAssetMenu(FStringView Id, const FPropertyPickerView& Picker);
};

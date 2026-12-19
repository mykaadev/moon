#pragma once

#include "CoreMinimal.h"
#include "Properties/PropertiesTypes.h"
#include "UI/Data/FUIDrop.h"
#include "UI/UITypes.h"

// The one asset picker: a compact field with the asset's small picture, and a menu of rows with pictures
class SAssetPicker final
{
public: // Functions
    SAssetPicker() = delete;

    /** Draws Picker's field Width pixels wide and its menu while open; the index picked or dropped, or IndexNone */
    [[nodiscard]] static int32 Draw(FStringView Id, const FPropertyPickerView& Picker, EUIIcon Icon, FColor IconColor, float Width);

    /** Draws a field-like button with an icon or thumbnail and Label; true when clicked */
    [[nodiscard]] static bool DrawField(FStringView Id, EUIIcon Icon, FColor IconColor, FStringView Label, bool bMissing, float Width,
        const FAssetThumbnailView* Thumbnail, bool bWelcome, FUIDrop& OutDrop);

    /** Draws what a picker can be, with a search when it has one; returns the index picked */
    [[nodiscard]] static int32 DrawMenu(FStringView Id, const FPropertyPickerView& Picker);

    /** Draws an asset of a picker, with its picture and type; true when clicked */
    [[nodiscard]] static bool DrawRow(FStringView Id, const FPropertyPickerView& Picker, int32 Index);

private: // Functions
    /** The index of the asset dragged over the window when Picker has it; IndexNone when not */
    [[nodiscard]] static int32 FindDragged(const FPropertyPickerView& Picker);
};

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

    /** Draws Field, Width pixels wide, and its menu while open; returns the asset picked or dropped, unset for none.
        GetPicker makes the choices, and runs only while the menu is open or an asset is dragged */
    [[nodiscard]] static TOptional<FAssetId> Draw(FStringView Id, const FPropertyPickerView& Field,
        const TFunction<FPropertyPickerView()>& GetPicker, EUIIcon Icon, FColor IconColor, float Width);

    /** Draws a field-like button with an icon or thumbnail and Label; true when clicked */
    [[nodiscard]] static bool DrawField(FStringView Id, EUIIcon Icon, FColor IconColor, FStringView Label, bool bMissing, float Width,
        const FAssetThumbnailView* Thumbnail, bool bWelcome, FUIDrop& OutDrop);

    /** Draws what a picker can be, with a search when it has one; returns the index picked */
    [[nodiscard]] static int32 DrawMenu(FStringView Id, const FPropertyPickerView& Picker);

    /** Draws an asset of a picker, with its picture and type; true when clicked */
    [[nodiscard]] static bool DrawRow(FStringView Id, const FPropertyPickerView& Picker, int32 Index);

private: // Functions
    /** The asset dragged over the window when the picker that GetPicker makes has it; unset when not */
    [[nodiscard]] static TOptional<FAssetId> FindDragged(const TFunction<FPropertyPickerView()>& GetPicker);
};

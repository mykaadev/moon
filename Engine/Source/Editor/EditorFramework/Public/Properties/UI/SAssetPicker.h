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
        GetPicker makes the choices, and runs only while the menu is open. An asset dropped is one of Assets, of Type or of any
        type when that is empty; without Assets, it is one of the choices */
    [[nodiscard]] static TOptional<FAssetId> Draw(FStringView Id, const FPropertyPickerView& Field,
        const TFunction<FPropertyPickerView()>& GetPicker, EUIIcon Icon, FColor IconColor, float Width,
        const class MAssetRegistry* Assets = nullptr, FName Type = FName());

    /** Draws a field-like button with an icon or thumbnail and Label; true when clicked */
    [[nodiscard]] static bool DrawField(FStringView Id, EUIIcon Icon, FColor IconColor, FStringView Label, bool bMissing, float Width,
        const FAssetThumbnailView* Thumbnail, bool bWelcome, FUIDrop& OutDrop);

    /** Draws what a picker can be, with a search when it has one; returns the index picked */
    [[nodiscard]] static int32 DrawMenu(FStringView Id, const FPropertyPickerView& Picker);

    /** Draws an asset of a picker, with its picture and type; true when clicked */
    [[nodiscard]] static bool DrawRow(FStringView Id, const FPropertyPickerView& Picker, int32 Index);

private: // Functions
    /** The asset dragged over the window when Draw takes it; unset when not */
    [[nodiscard]] static TOptional<FAssetId> FindDragged(
        const TFunction<FPropertyPickerView()>& GetPicker, const class MAssetRegistry* Assets, FName Type);

    /** What the asset row Index of Picker shows beside its name */
    [[nodiscard]] static FPropertyPickerAsset DescribeRow(const FPropertyPickerView& Picker, int32 Index);

    /** Draws what is in an asset row: the picture, then the name over the type in its color; the one in use is marked */
    static void DrawRowContent(const class SUICanvas& Row, const FPropertyPickerView& Picker, int32 Index);
};

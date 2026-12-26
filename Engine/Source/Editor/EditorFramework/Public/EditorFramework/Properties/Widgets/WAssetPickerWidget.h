#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"
#include "UI/Types/FUIDrop.h"
#include "UI/Types/UITypes.h"

// The one asset picker: a compact field with the asset's small picture, and a menu of rows with pictures
class WAssetPickerWidget final
{
public: // Functions
    WAssetPickerWidget() = delete;

    /** Draws Field, Width pixels wide, and its menu while open; returns the asset picked or dropped, unset for none.
        GetPicker makes the choices, and runs as the menu opens. An asset dropped is one of Assets, of Type or of any
        type when that is empty; without Assets, it is one of the choices */
    [[nodiscard]] static TOptional<FAssetId> Draw(FStringView Id, const FPropertyPickerView& Field,
        const TFunction<FPropertyPickerView()>& GetPicker, FUIIcon Icon, FColor IconColor, float Width,
        const class MAssetRegistry* Assets = nullptr, FName Type = FName());

    /** Draws a field-like button with an icon or thumbnail, if any, and Label, fainter with bFaint; true when clicked */
    [[nodiscard]] static bool DrawField(FStringView Id, FUIIcon Icon, FColor IconColor, FStringView Label, bool bMissing, bool bFaint, float Width,
        const FAssetThumbnailView* Thumbnail, bool bWelcome, FUIDrop& OutDrop);

    /** Draws what a picker can be, with a search when it has one; returns the index picked */
    [[nodiscard]] static int32 DrawMenu(FStringView Id, const FPropertyPickerView& Picker);

    /** DrawMenu for a list that grows with the project: GetPicker runs once as the menu opens, or in every frame when what it
        makes has no search. On a pick, OutPicker is the list that the index picked is of */
    [[nodiscard]] static int32 DrawMenu(FStringView Id, const TFunction<FPropertyPickerView()>& GetPicker, FPropertyPickerView& OutPicker);

    /** Draws an asset of a picker, with its picture and type; true when clicked */
    [[nodiscard]] static bool DrawRow(FStringView Id, const FPropertyPickerView& Picker, int32 Index);

private: // Functions
    /** The picker menu that is open */
    [[nodiscard]] static struct FPropertyPickerMenu& GetOpenMenu();

    /** The places in Picker of the entries that Search shows; all of them without a search */
    [[nodiscard]] static TArray<int32> FindShown(const FPropertyPickerView& Picker, const class WUIMenuSearchWidget* Search);

    /** Draws the entries Shown of Picker, those out of view as empty room; returns the index picked */
    [[nodiscard]] static int32 DrawRows(
        FStringView Id, const FPropertyPickerView& Picker, class WUIMenuSearchWidget* Search, const TArray<int32>& Shown);

    /** The size of an asset row, in pixels */
    [[nodiscard]] static FVector2 GetRowSize();

    /** The asset dragged over the window when Draw takes it; unset when not */
    [[nodiscard]] static TOptional<FAssetId> FindDragged(
        const TFunction<FPropertyPickerView()>& GetPicker, const class MAssetRegistry* Assets, FName Type);

    /** What the asset row Index of Picker shows beside its name */
    [[nodiscard]] static FPropertyPickerAsset DescribeRow(const FPropertyPickerView& Picker, int32 Index);

    /** Draws what is in an asset row: the picture, then the name over the type in its color; the one in use is marked */
    static void DrawRowContent(const class WUICanvasWidget& Row, const FPropertyPickerView& Picker, int32 Index);
};

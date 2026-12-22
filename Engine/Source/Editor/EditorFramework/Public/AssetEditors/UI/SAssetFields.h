#pragma once

#include "AssetEditors/Data/FAssetFieldsData.h"
#include "CoreMinimal.h"
#include "Properties/PropertiesTypes.h"

// The column beside an open asset: sections that fold, each over the fields of one struct
class SAssetFields final
{
public: // Functions
    /** The column of InData, InWidth pixels wide */
    SAssetFields(FAssetFieldsData& InData, float InWidth);

    /** Draws the section Name over the fields of Struct in Object; true when a value changed, after OnBeforeEdit */
    [[nodiscard]] bool Draw(FStringView Name, const struct FStructInfo& Struct, void* Object, FPropertyGridContext Context,
        const FPropertyEditFunction& OnBeforeEdit = {});

    /** Draws the header row of the section Name at Top; a click folds or opens it */
    void DrawHeader(const class SUICanvas& Canvas, FStringView Name, float Top);

    /** True while the section Name is folded shut; a search opens every section */
    [[nodiscard]] static bool IsFolded(const FAssetFieldsData& Data, FStringView Name);

    /** Where a label starts, in UI pixels */
    static constexpr float LabelIndent = 24.0f;

private: // Variables
    /** The column's state */
    FAssetFieldsData& Data;

    /** The column's width in pixels */
    float Width = 0.0f;
};

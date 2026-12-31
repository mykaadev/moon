#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/AssetEditors/Types/FAssetFieldsData.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"

// The buttons at the right end of the header of a section that is a part of an asset
struct FAssetSectionButtons final
{
    /** False while the part is left out; a click on the eye changes it */
    bool bOn = true;

    /** True once the cross was clicked */
    bool bRemoved = false;
};

// The column beside an open asset: sections that fold, each over the fields of one struct
class WAssetFieldsWidget final
{
public: // Functions
    /** The column of InData, InWidth pixels wide */
    WAssetFieldsWidget(FAssetFieldsData& InData, float InWidth);

    /** Draws the section Name over the fields of Struct in Object; true when a value changed, after OnBeforeEdit.
     * Title is what it says, when that is not its name */
    [[nodiscard]] bool Draw(FStringView Name, const struct FStructInfo& Struct, void* Object, FPropertyGridContext Context,
        const FPropertyEditFunction& OnBeforeEdit = {}, FStringView Title = {});

    /** The same for a part that a person can leave out or remove with Buttons. Title is what it says; Name tells it from other parts */
    [[nodiscard]] bool DrawPart(FStringView Name, FStringView Title, const FStructInfo& Struct, void* Object, FPropertyGridContext Context, FAssetSectionButtons& Buttons);

    /** The column's state, such as its search */
    [[nodiscard]] const FAssetFieldsData& GetData() const { return Data; }

    /** Draws the header row of the section Name at Top; a click folds or opens it */
    void DrawHeader(const class WUICanvasWidget& Canvas, FStringView Name, float Top);

    /** True while the section Name is folded shut; a search opens every section */
    [[nodiscard]] static bool IsFolded(const FAssetFieldsData& Data, FStringView Name);

    /** Where a label starts, in UI pixels */
    static constexpr float LabelIndent = 24.0f;

private: // Functions
    /** Draws the header row of the section Name, which says Title, with Buttons unless they are null */
    void DrawHeaderRow(const WUICanvasWidget& Canvas, FStringView Name, FStringView Title, float Top, FAssetSectionButtons* Buttons);

private: // Variables
    /** The column's state */
    FAssetFieldsData& Data;

    /** The column's width in pixels */
    float Width = 0.0f;
};

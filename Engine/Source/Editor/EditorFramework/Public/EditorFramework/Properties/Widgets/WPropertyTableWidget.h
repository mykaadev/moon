#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Properties/Types/PropertiesTypes.h"

// Draws many reflected objects as a table: a row for each object, a column for each property
class WPropertyTableWidget final
{
public: // Functions
    WPropertyTableWidget() = delete;

    /** Draws Rows as the table Id, Height pixels tall or 0 for all there is; what happened in it.
     * With Sort a click on a header changes it, and the caller gives Rows in that order: column 0 is the name, then those of BuildColumns */
    [[nodiscard]] static FPropertyTableEvent Draw(FStringView Id, TArrayView<const FPropertyTableRow> Rows, const FPropertyGridContext& Context,
        float Height = 0.0f, const TFunction<void(int32 Row, const FPropertyEdit& Edit)>& OnBeforeEdit = {}, struct FUITableSort* Sort = nullptr);

private:
    /** Draws the value of Row's object at the column Path; true when it changed */
    [[nodiscard]] static bool DrawCell(const TArray<FPropertyRowView>& Values, FStringView Path, const FPropertyGridContext& Context,
        const FPropertyEditFunction& OnBeforeEdit);
};

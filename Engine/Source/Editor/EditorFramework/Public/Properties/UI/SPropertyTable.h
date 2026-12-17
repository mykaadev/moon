#pragma once

#include "CoreMinimal.h"
#include "Properties/PropertiesTypes.h"

// Draws many reflected objects as a table: a row for each object, a column for each property
class SPropertyTable final
{
public: // Functions
    SPropertyTable() = delete;

    /** Draws Rows as the table Id, Height pixels tall or 0 for all there is; what happened in it */
    [[nodiscard]] static FPropertyTableEvent Draw(FStringView Id, TArrayView<const FPropertyTableRow> Rows, const FPropertyGridContext& Context,
        float Height = 0.0f, const TFunction<void(int32 Row, const FPropertyEdit& Edit)>& OnBeforeEdit = {});

private:
    /** Draws the value of Row's object at the column Path; true when it changed */
    [[nodiscard]] static bool DrawCell(const TArray<FPropertyRowView>& Values, FStringView Path, const FPropertyGridContext& Context,
        const FPropertyEditFunction& OnBeforeEdit);
};

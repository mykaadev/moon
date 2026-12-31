#pragma once

#include "Core/CoreMinimal.h"

// Text with tabs between cells and a line for each row: what spreadsheets such as Excel and Google Sheets copy and paste
class LTabbedTextLibrary final
{
public: // Functions
    LTabbedTextLibrary() = delete;

    /** Rows as text; a cell that holds a tab, a line break or a quotation mark goes into quotation marks */
    [[nodiscard]] static FString Write(TArrayView<const TArray<FString>> Rows);

    /** The rows in Text; a line without anything in it is left out */
    [[nodiscard]] static TArray<TArray<FString>> Read(FStringView Text);
};

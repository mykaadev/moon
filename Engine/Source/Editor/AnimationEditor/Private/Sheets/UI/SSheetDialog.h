#pragma once

#include "CoreMinimal.h"
#include "Sheets/Data/FSheetDialogData.h"

// The dialog that makes animations of a sheet: what goes for all rows, and a line for each row with its name and direction
class SSheetDialog final
{
public: // Functions
    SSheetDialog() = delete;

    /** Draws the dialog while it is open; the set when it made the animations in this frame */
    [[nodiscard]] static FAssetId Draw(FSheetDialogData& Data, class MEditorContext& Editor);

private: // Functions
    /** Draws the line of the row Index */
    static void DrawRow(FSheetDialogData& Data, MEditorContext& Editor, int32 Index);

    /** Draws the row Index as it plays */
    static void DrawPicture(const FSheetDialogData& Data, MEditorContext& Editor, int32 Index);

    /** Draws the arrow of the row Index, and the menu that changes it */
    static void DrawDirection(FSheetDialogData& Data, int32 Index);

private: // Variables
    /** The dialog */
    static constexpr FStringView DialogId = "Animation.Sheet";
};

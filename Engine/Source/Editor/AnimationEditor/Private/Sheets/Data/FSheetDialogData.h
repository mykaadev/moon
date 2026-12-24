#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Sheets/Data/FSheetData.h"

// The dialog that makes animations of a sheet
struct FSheetDialogData final
{
    /** The sheet */
    FAssetId Texture;

    /** Its pieces */
    FSpriteSheet Sheet;

    /** What was chosen for all rows */
    FSheetOptions Options;

    /** The rows of the sheet */
    TArray<FSheetRow> Rows;

    /** What the flipbooks are named after */
    FString Name;

    /** The name of a new set */
    FString SetName;

    /** Why it did not work; empty when all is well */
    FString Problem;

    /** True until the dialog is on the screen */
    bool bOpen = false;
};

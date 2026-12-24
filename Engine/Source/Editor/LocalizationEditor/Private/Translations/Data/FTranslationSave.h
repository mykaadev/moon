#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Localization/Data/FLanguage.h"
#include "Misc/TResult.h"

// One language file while a worker thread writes it
struct FTranslationSave final
{
    /** The language file */
    FAssetId Asset;

    /** Its path on the disk, and the one that people see */
    FString Path;
    FString Title;

    /** What the file must still have; other data is from someone else and stays */
    FString Known;

    /** What to write */
    FLanguage Language;

    /** The number of changes in Language */
    uint64 EditCount = 0;

    /** The text that was written */
    FString Data;

    /** True when the file has other data than Known, so nothing was written */
    bool bOthersWrote = false;

    /** Why the file could not be written */
    TResult<void> Result;
};

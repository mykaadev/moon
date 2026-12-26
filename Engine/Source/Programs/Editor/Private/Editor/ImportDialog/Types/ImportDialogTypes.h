#pragma once

#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "Core/Jobs/Types/JobsTypes.h"

// A file in the Import dialog
struct FImportFileView final
{
    /** The file, and what it becomes */
    FAssetImport Import;

    /** Its size on the disk, such as "2.4 MB" */
    FString FileSize;

    /** The job that measures a model; empty for other files */
    FJobHandle Measuring;

    /** What the model measures at scale 1, in centimeters; zero when it cannot be read */
    TSharedPtr<FVector> Measured;
};

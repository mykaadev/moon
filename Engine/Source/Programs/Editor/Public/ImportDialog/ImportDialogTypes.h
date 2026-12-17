#pragma once

#include "Commands/AuthoringCommandsTypes.h"
#include "CoreMinimal.h"
#include "Jobs/JobsTypes.h"

// A file in the Import dialog
struct FImportFileView final
{
    /** The file, and what it becomes */
    FAssetImport Import;

    /** Its size on the disk, such as "2.4 MB" */
    FString FileSize;

    /** The job that measures a model; empty for other files */
    FJobHandle Measuring;

    /** What the model measures at scale 1, in centimeters; written by the job, zero when it cannot be read */
    TSharedPtr<FVector> Measured;
};

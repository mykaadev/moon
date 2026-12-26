#pragma once

#include "Assets/Types/FAssetMeta.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/CoreMinimal.h"
#include "Editor/ImportDialog/Types/ImportDialogTypes.h"

// The Import dialog's state
struct FImportDialogData final
{
    /** The files that wait for an answer; none while the dialog is closed */
    TArray<FImportFileView> Files;

    /** The settings that the new files take, one for each type that has any */
    TArray<FAssetMeta> Settings;

    /** What asset.import is run with, but for the settings */
    FCommandArguments Arguments;

    /** The folder they go into, such as Content/Props, or the asset that the file takes the place of */
    FString Target;

    /** True until the dialog is opened */
    bool bOpen = false;
};

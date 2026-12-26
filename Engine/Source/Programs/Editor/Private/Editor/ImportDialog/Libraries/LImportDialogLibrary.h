#pragma once

#include "Core/Commands/Types/CommandsTypes.h"
#include "Core/CoreMinimal.h"
#include "Editor/AssetViewerPanel/Types/AssetViewerPanelTypes.h"
#include "Editor/ImportDialog/Types/FImportDialogData.h"

// Holds files that need a choice, such as model scale
class LImportDialogLibrary final
{
public: // Functions
    LImportDialogLibrary() = delete;

    /** The dialog's id */
    static constexpr FStringView DialogId = "Import Files";

    /** Brings Files into Folder, or into Content when it is not the project's */
    [[nodiscard]] static TResult<FString> Open(FImportDialogData& Data, class MEditor& Editor, const TArray<FString>& Files,
        FStringView Folder, FAssetId Replacing);

    /** True once after Open found something to choose */
    [[nodiscard]] static bool TakeOpen(FImportDialogData& Data);

    /** Imports the files with the chosen settings, shows the last one, and gives an undo notice */
    [[nodiscard]] static TResult<FString> Import(FImportDialogData& Data, class MEditor& Editor);

    /** Forgets the files */
    static void Cancel(FImportDialogData& Data);

    /** How many new files take the settings Settings */
    [[nodiscard]] static int32 CountNew(const FImportDialogData& Data, const FAssetMeta& Settings);

    /** How large File comes in: a model in the world, any other on the disk */
    [[nodiscard]] static FString GetSize(const FImportDialogData& Data, const FImportFileView& File);

    /** What looks wrong with the size of a new model and how to fix it; unset when nothing does */
    [[nodiscard]] static TOptional<FAssetSizeHintView> FindSizeHint(const FImportDialogData& Data);

    /** Makes the new models Factor times larger */
    static void Scale(FImportDialogData& Data, float Factor);

private: // Functions
    /** File as a row; a model starts to be measured */
    [[nodiscard]] static FImportFileView MakeFile(class MEditor& Editor, const FAssetImport& File);

    /** What File measures with the chosen scale, in centimeters; unset when not a new model */
    [[nodiscard]] static TOptional<FVector> FindMeasure(const FImportDialogData& Data, const FImportFileView& File);
};

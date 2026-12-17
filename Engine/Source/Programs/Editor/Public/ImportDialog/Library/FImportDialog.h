#pragma once

#include "AssetViewerPanel/AssetViewerPanelTypes.h"
#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"
#include "ImportDialog/Data/FImportDialogData.h"

// What the Import dialog does: files that come into the project wait in it while there is something to choose, such as
// the scale of a model. Files without a choice, such as sounds and those that take an asset's place, come in at once
//
//     SMenuList::Notify(FImportDialog::Open(Data, Editor, Files, "Content/Props", FAssetId()));
class FImportDialog final
{
public: // Functions
    FImportDialog() = delete;

    /** The dialog's id */
    static constexpr FStringView DialogId = "Import Files";

    /** Brings Files into Folder, or into Content when it is not the project's, or the one file in the place of Replacing.
     *  Files that come while others wait join them */
    [[nodiscard]] static TResult<FString> Open(FImportDialogData& Data, class MEditor& Editor, const TArray<FString>& Files,
        FStringView Folder, FAssetId Replacing);

    /** True once after Open found something to choose */
    [[nodiscard]] static bool TakeOpen(FImportDialogData& Data);

    /** Imports the files with the chosen settings, shows the last one, and tells with a notice whose button takes it back */
    [[nodiscard]] static TResult<FString> Import(FImportDialogData& Data, class MEditor& Editor);

    /** Forgets the files */
    static void Cancel(FImportDialogData& Data);

    /** How many new files take the settings Settings */
    [[nodiscard]] static int32 CountNew(const FImportDialogData& Data, const FAssetMeta& Settings);

    /** How large File comes in: a model in the world, any other on the disk */
    [[nodiscard]] static FString GetSize(const FImportDialogData& Data, const FImportFileView& File);

    /** What looks wrong with the size of a new model, with its name, and how to put it right; unset when nothing does */
    [[nodiscard]] static TOptional<FAssetSizeHintView> FindSizeHint(const FImportDialogData& Data);

    /** Makes the new models Factor times larger */
    static void Scale(FImportDialogData& Data, float Factor);

private: // Functions
    /** File as a row; a model starts to be measured */
    [[nodiscard]] static FImportFileView MakeFile(class MEditor& Editor, const FAssetImport& File);

    /** What File measures with the chosen scale, in centimeters; unset for a file that is not a new model, or is not
     *  measured yet */
    [[nodiscard]] static TOptional<FVector> FindMeasure(const FImportDialogData& Data, const FImportFileView& File);
};

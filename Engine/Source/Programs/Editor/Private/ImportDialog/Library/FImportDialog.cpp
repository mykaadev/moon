#include "ImportDialog/Library/FImportDialog.h"

#include "Application/MApplication.h"
#include "AssetViewerPanel/Library/FAssetViewer.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Common/Library/FEditorText.h"
#include "ContentBrowserPanel/UI/SContentBrowserPanel.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "MEditor.h"
#include "Meshes/Library/FGltfFile.h"
#include "Reflection/Library/FPropertyText.h"
#include "UI/MUIContext.h"

/** The folder of the project's own assets */
static constexpr FStringView ProjectRoot = "Content";

TResult<FString> FImportDialog::Open(FImportDialogData& Data, MEditor& Editor, const TArray<FString>& Files,
    FStringView Folder, FAssetId Replacing)
{
    if (!Editor.CanEdit())
    {
        return MakeError("Stop the game before you import files.");
    }
    TArray<FString> Sources;
    if (!Replacing.IsValid())
    {
        for (const FImportFileView& Waiting : Data.Files)
        {
            Sources.Add(Waiting.Import.Source);
        }
    }
    for (const FString& File : Files)
    {
        Sources.AddUnique(FPath::Normalize(File));
    }

    // What the command would do with them
    MCommandArguments Arguments;
    Arguments.SetArgument("file", FString::Join(Sources, "|"));
    Arguments.SetArgument("replace", "true");
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Replaced = Registry.FindAsset(Replacing);
    if (Replaced != nullptr)
    {
        Arguments.SetArgument("asset", Replacing.ToString());
    }
    const bool bOwn = Folder == ProjectRoot || Folder.StartsWith(FString::Format("{}/", ProjectRoot));
    if (bOwn)
    {
        Arguments.SetArgument("folder", Folder);
    }
    const TResult<TArray<FAssetImport>> Imports = FAssetCommands::PlanImport(Arguments, Editor.GetAuthoringContext());
    ENGINE_RETURN_IF_ERROR(Imports);

    // The settings of the new ones, as their neighbors have them
    Data = FImportDialogData();
    Data.Arguments = MoveTemp(Arguments);
    Data.Target = Replaced != nullptr ? MAssetRegistry::GetDisplayName(*Replaced) : FString(bOwn ? Folder : ProjectRoot);
    for (const FAssetImport& File : *Imports)
    {
        FAssetMeta Meta = File.Meta;
        if (!File.Replaced.IsSet() && FAssetMetaFile::FindImport(Meta).Struct != nullptr && CountNew(Data, Meta) == 0)
        {
            Data.Settings.Add(MoveTemp(Meta));
        }
        Data.Files.Add(MakeFile(Editor, File));
    }
    Data.bOpen = !Data.Settings.IsEmpty();
    return Data.bOpen ? TResult<FString>(FString()) : Import(Data, Editor);
}

bool FImportDialog::TakeOpen(FImportDialogData& Data)
{
    const bool bOpen = Data.bOpen;
    Data.bOpen = false;
    return bOpen;
}

TResult<FString> FImportDialog::Import(FImportDialogData& Data, MEditor& Editor)
{
    MCommandArguments Arguments = Data.Arguments;
    if (!Data.Settings.IsEmpty())
    {
        FString Text;
        for (FAssetMeta& Meta : Data.Settings)
        {
            const FImportSettings Import = FAssetMetaFile::FindImport(Meta);
            Text += FPropertyText::Write(*Import.Struct, Import.Values);
        }
        Arguments.SetArgument("settings", Text);
    }
    Cancel(Data);
    const TResult<FCommandResult> Imported = Editor.GetCommands().Run("asset.import", Arguments, EChangeSource::Editor);
    ENGINE_RETURN_IF_ERROR(Imported);
    Editor.GetTool<SContentBrowserPanel>().BrowseTo(FAssetId(Imported->Asset));
    FUINotifyAction Action;
    Action.Label = "Undo";
    Action.Run = [&Editor]()
    {
        (void)Editor.RunCommand("asset.undo");
    };
    Editor.GetApplication().GetUI().Notify(EUINotify::Success, Imported->Message, MoveTemp(Action));
    return FString();
}

void FImportDialog::Cancel(FImportDialogData& Data)
{
    Data = FImportDialogData();
}

int32 FImportDialog::CountNew(const FImportDialogData& Data, const FAssetMeta& Settings)
{
    int32 Count = 0;
    for (const FImportFileView& File : Data.Files)
    {
        Count += !File.Import.Replaced.IsSet() && File.Import.Meta.Type == Settings.Type ? 1 : 0;
    }
    return Count;
}

FString FImportDialog::GetSize(const FImportDialogData& Data, const FImportFileView& File)
{
    const TOptional<FVector> Measure = FindMeasure(Data, File);
    return Measure.IsSet() ? FEditorText::FormatSize(*Measure) : File.FileSize;
}

TOptional<FAssetSizeHintView> FImportDialog::FindSizeHint(const FImportDialogData& Data)
{
    for (const FImportFileView& File : Data.Files)
    {
        const TOptional<FVector> Measure = FindMeasure(Data, File);
        if (!Measure.IsSet())
        {
            continue;
        }
        if (TOptional<FAssetSizeHintView> Hint = FAssetViewer::FindSizeHint(*Measure); Hint.IsSet())
        {
            Hint->Text = FString::Format("{}: {}", FPath::GetFileName(File.Import.Source), Hint->Text);
            return Hint;
        }
    }
    return {};
}

void FImportDialog::Scale(FImportDialogData& Data, float Factor)
{
    for (FAssetMeta& Meta : Data.Settings)
    {
        Meta.MeshImport.Scale *= Factor;
    }
}

FImportFileView FImportDialog::MakeFile(MEditor& Editor, const FAssetImport& File)
{
    FImportFileView View;
    View.Import = File;
    View.FileSize = FEditorText::FormatBytes(FFileSystem::GetFileSize(File.Source).Get(0));
    if (File.Type->Name != FAssetsAssetTypes::Mesh || File.Replaced.IsSet())
    {
        return View;
    }

    // Read beside the frame, since a model can be large
    View.Measured = MakeShared<FVector>(FVector::Zero());
    View.Measuring = Editor.GetApplication().GetSubsystem<MJobSystem>().Start(1, 1,
        [Source = File.Source, Measured = View.Measured](int32, int32, int32)
    {
        if (const TResult<FMeshData> Mesh = FGltfFile::Load(Source); Mesh.IsOk())
        {
            *Measured = Mesh->BoundsMax - Mesh->BoundsMin;
        }
    });
    return View;
}

TOptional<FVector> FImportDialog::FindMeasure(const FImportDialogData& Data, const FImportFileView& File)
{
    if (!File.Measured.IsValid() || !MJobSystem::IsDone(File.Measuring) || *File.Measured == FVector::Zero())
    {
        return {};
    }
    const FAssetMeta* const Settings = Data.Settings.FindByPredicate([&File](const FAssetMeta& Meta)
    {
        return Meta.Type == File.Import.Meta.Type;
    });
    return *File.Measured * (Settings != nullptr ? Settings->MeshImport.Scale : 1.0f);
}

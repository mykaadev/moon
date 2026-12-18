#include "ImportDialog/UI/SImportDialog.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "FileSystem/Library/FPath.h"
#include "ImportDialog/Library/FImportDialog.h"
#include "MEditor.h"
#include "Menus/UI/SMenuList.h"
#include "Properties/UI/SPropertyGrid.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

/** The most files that show without a scroll bar */
static constexpr int32 MaxRows = 10;

SImportDialog::SImportDialog(MEditor& InEditor, FImportDialogData& InData)
    : Editor(InEditor), Data(InData)
{
}

void SImportDialog::Draw()
{
    if (FImportDialog::TakeOpen(Data))
    {
        SUI::OpenConfirm(FImportDialog::DialogId);
    }
    if (!SUI::BeginDialog(FImportDialog::DialogId, Data.Files.Num() == 1 ? FString("Import 1 File") : FString::Format("Import {} Files", Data.Files.Num())))
    {
        return;
    }

    // The keys of a value that is typed or dragged are its own
    const bool bTakeKeys = !SUI::IsAnyItemActive();
    SUI::Text(FString::Format("Into {}", Data.Target), EUITone::Muted);
    SUI::Space(6.0f);
    DrawFiles();
    for (FAssetMeta& Settings : Data.Settings)
    {
        DrawSettings(Settings);
    }
    if (const TOptional<FAssetSizeHintView> Hint = FImportDialog::FindSizeHint(Data); Hint.IsSet())
    {
        SUI::Space(4.0f);
        SUI::TextWrapped(Hint->Text, EUITone::Warning);
        if (SUI::Button(Hint->Fix))
        {
            FImportDialog::Scale(Data, Hint->Factor);
        }
        SUI::Tooltip(FString::Format("{}\nChanges the import scale of the new models.", Hint->Fix));
    }
    const EUIConfirm Answer = SUI::DialogButtons("Import", EUIButton::Primary, true, bTakeKeys);
    if (Answer != EUIConfirm::Waiting)
    {
        SUI::CloseDialog();
    }
    SUI::EndDialog();

    if (Answer == EUIConfirm::Confirmed)
    {
        SMenuList::Notify(FImportDialog::Import(Data, Editor));
    }
    else if (Answer == EUIConfirm::Cancelled)
    {
        FImportDialog::Cancel(Data);
    }
}

void SImportDialog::DrawFiles()
{
    static constexpr FUIColumn Columns[] = {
        FUIColumn::Stretched("File"), FUIColumn::Fixed("Size", 130.0f), FUIColumn::Fixed("Result", 80.0f)};

    // This line sets the dialog's width
    {
        const SUICanvas Width("Import.Width", FVector2(SUI::GetDialogWidth(), 1.0f));
    }
    if (!SUI::BeginTable("Import.Files", Columns, SUI::GetTableHeight(FMath::Min(Data.Files.Num(), MaxRows))))
    {
        return;
    }
    for (const FImportFileView& File : Data.Files)
    {
        const FString Name = FPath::GetFileName(File.Import.Source);
        SUI::TableRow();
        SUI::TableColumn();
        SUI::Icon(File.Import.Type->Icon, FUIStyles::GetHueColor(SUI::GetStyle(), File.Import.Type->Hue));
        SUI::SameLine(6.0f);
        SUI::Text(Name);
        SUI::Tooltip(FString::Format("{} \xC2\xB7 {}", File.Import.Type->GetLabel(), File.Import.Source));
        SUI::TableColumn();
        const FString Size = FImportDialog::GetSize(Data, File);
        SUI::Text(Size, EUITone::Muted);
        SUI::Tooltip(Size);
        SUI::TableColumn();
        const bool bNew = !File.Import.Replaced.IsSet();
        SUI::Text(bNew ? "New" : "Replaces", bNew ? EUITone::Ok : EUITone::Accent);
        SUI::Tooltip(bNew ? FString("A new asset")
                          : FString::Format("{} takes the new contents. What uses it keeps working, and its settings stay",
                                MAssetRegistry::GetDisplayName(*File.Import.Replaced)));
    }
    SUI::EndTable();
}

void SImportDialog::DrawSettings(FAssetMeta& Settings)
{
    const FImportSettings Import = FAssetMetaFile::FindImport(Settings);
    const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(
        FName::FromRuntime(Settings.Type));
    SUI::Space(8.0f);
    SUI::PanelHeader(Type->GetLabel(), FString::FormatCount(FImportDialog::CountNew(Data, Settings), "new file", "new files"));
    (void)SPropertyGrid::Draw(FString::Format("Import.{}", Settings.Type), *Import.Struct, Import.Values, FPropertyGridContext());
}

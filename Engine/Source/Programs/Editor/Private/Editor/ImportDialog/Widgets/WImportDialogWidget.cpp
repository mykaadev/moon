#include "Editor/ImportDialog/Widgets/WImportDialogWidget.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Editor/ImportDialog/Libraries/LImportDialogLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Properties/Widgets/WPropertyGridWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"

/** The most files that show without a scroll bar */
static constexpr int32 MaxRows = 10;

WImportDialogWidget::WImportDialogWidget(MEditor& InEditor, FImportDialogData& InData)
    : Editor(InEditor), Data(InData)
{
}

void WImportDialogWidget::Draw()
{
    if (LImportDialogLibrary::TakeOpen(Data))
    {
        LUILibrary::OpenConfirm(LImportDialogLibrary::DialogId);
    }
    if (!LUILibrary::BeginDialog(LImportDialogLibrary::DialogId, Data.Files.Num() == 1 ? FString("Import 1 File") : FString::Format("Import {} Files", Data.Files.Num())))
    {
        return;
    }

    // The keys of a value that is typed or dragged are its own
    const bool bTakeKeys = !LUILibrary::IsAnyItemActive();
    LUILibrary::Text(FString::Format("Into {}", Data.Target), EUITone::Muted);
    LUILibrary::Space(6.0f);
    DrawFiles();
    for (FAssetMeta& Settings : Data.Settings)
    {
        DrawSettings(Settings);
    }
    if (const TOptional<FAssetSizeHintView> Hint = LImportDialogLibrary::FindSizeHint(Data); Hint.IsSet())
    {
        LUILibrary::Space(4.0f);
        LUILibrary::TextWrapped(Hint->Text, EUITone::Warning);
        if (LUILibrary::Button(Hint->Fix))
        {
            LImportDialogLibrary::Scale(Data, Hint->Factor);
        }
        LUILibrary::Tooltip(FString::Format("{}\nChanges the import scale of the new models.", Hint->Fix));
    }
    const EUIConfirm Answer = LUILibrary::DialogButtons("Import", EUIButton::Primary, true, bTakeKeys);
    if (Answer != EUIConfirm::Waiting)
    {
        LUILibrary::CloseDialog();
    }
    LUILibrary::EndDialog();

    if (Answer == EUIConfirm::Confirmed)
    {
        WMenuListWidget::Notify(LImportDialogLibrary::Import(Data, Editor));
    }
    else if (Answer == EUIConfirm::Cancelled)
    {
        LImportDialogLibrary::Cancel(Data);
    }
}

void WImportDialogWidget::DrawFiles()
{
    static constexpr FUIColumn Columns[] = {
        FUIColumn::Stretched("File"), FUIColumn::Fixed("Size", 130.0f), FUIColumn::Fixed("Result", 80.0f)};

    // This line sets the dialog's width
    {
        const WUICanvasWidget Width("Import.Width", FVector2(LUILibrary::GetDialogWidth(), 1.0f));
    }
    if (!LUILibrary::BeginTable("Import.Files", Columns, LUILibrary::GetTableHeight(LMathLibrary::Min(Data.Files.Num(), MaxRows))))
    {
        return;
    }
    for (const FImportFileView& File : Data.Files)
    {
        const FString Name = LPathLibrary::GetFileName(File.Import.Source);
        LUILibrary::TableRow();
        LUILibrary::TableColumn();
        LUILibrary::Icon(File.Import.Type->Icon, LUIStylesLibrary::GetHueColor(LUILibrary::GetStyle(), File.Import.Type->Hue));
        LUILibrary::SameLine(6.0f);
        LUILibrary::Text(Name);
        LUILibrary::Tooltip(FString::Format("{} \xC2\xB7 {}", File.Import.Type->GetLabel(), File.Import.Source));
        LUILibrary::TableColumn();
        const FString Size = LImportDialogLibrary::GetSize(Data, File);
        LUILibrary::Text(Size, EUITone::Muted);
        LUILibrary::Tooltip(Size);
        LUILibrary::TableColumn();
        const bool bNew = !File.Import.Replaced.IsSet();
        LUILibrary::Text(bNew ? "New" : "Replaces", bNew ? EUITone::Ok : EUITone::Accent);
        LUILibrary::Tooltip(bNew ? FString("A new asset")
                          : FString::Format("{} takes the new contents. What uses it keeps working, and its settings stay",
                                MAssetRegistry::GetDisplayName(*File.Import.Replaced)));
    }
    LUILibrary::EndTable();
}

void WImportDialogWidget::DrawSettings(FAssetMeta& Settings)
{
    const FImportSettings Import = LAssetFileLibrary::FindImport(Settings);
    const FAssetTypeDesc* const Type = Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(
        FName::FromRuntime(Settings.Type));
    LUILibrary::Space(8.0f);
    LUILibrary::PanelHeader(Type->GetLabel(), FString::FormatCount(LImportDialogLibrary::CountNew(Data, Settings), "new file", "new files"));

    // How soft a mesh is does not belong to getting it in. Its tab has that
    FPropertyGridContext Context;
    Context.HiddenProperties.Add("Wind");
    (void)WPropertyGridWidget::Draw(FString::Format("Import.{}", Settings.Type), *Import.Struct, Import.Values, Context);
}

#include "Editor/Autosave/Widgets/WRecoveryDialogWidget.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Editor/Autosave/Libraries/LAutosavesLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Libraries/LUIStylesLibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Types/FWorldAssetTypes.h"

void WRecoveryDialogWidget::Draw(FAutosaveData& Data, MEditor& Editor)
{
    if (!Data.Found.IsSet())
    {
        return;
    }
    if (!LUILibrary::BeginDialog(DialogId, "Moon Closed Unexpectedly"))
    {
        // It stays until it is answered, whatever else closes a dialog
        LUILibrary::OpenConfirm(DialogId);
        return;
    }
    LUILibrary::Message(EUITone::Warning, "This work was not saved:");
    LUILibrary::Space(4.0f);
    for (int32 Index = 0; Index < Data.Found->Documents.Num(); ++Index)
    {
        DrawDocument(Data, Editor, Index);
    }

    // Enter restores; no key throws the work away
    LUILibrary::Space(12.0f);
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Restore Unsaved Work") + LUILibrary::GetButtonWidth("Discard Unsaved Work") + LUILibrary::GetItemSpacing().X);
    const bool bRestore = LUILibrary::Button("Restore Unsaved Work", EUIButton::Primary) || LUILibrary::IsShortcutPressed("Enter", true);
    LUILibrary::Tooltip("Restore Unsaved Work (Enter)\nOpens what was open, with the unsaved work. The files stay as they are until you save.");
    LUILibrary::SameLine();
    const bool bDiscard = LUILibrary::Button("Discard Unsaved Work", EUIButton::Danger);
    LUILibrary::Tooltip("Discard Unsaved Work\nDeletes the recovered copy. This cannot be undone.");
    const bool bLater = LUILibrary::WasDialogClosed();
    if (bRestore || bDiscard || bLater)
    {
        LUILibrary::CloseDialog();
    }
    LUILibrary::EndDialog();

    if (bLater)
    {
        LAutosavesLibrary::KeepForLater(Data);
        LUILibrary::Notify(EUINotify::Info, "The unsaved work is kept. Search or run Restore Unsaved Work in the top bar to see it again.");
    }
    else if (bDiscard)
    {
        LAutosavesLibrary::Discard(Data, Editor);
    }
    else if (bRestore)
    {
        if (const TResult<void> Restored = LAutosavesLibrary::Restore(Data, Editor); Restored.IsError())
        {
            LUILibrary::Notify(EUINotify::Error, Restored.GetError().Message);
        }
    }
}

void WRecoveryDialogWidget::DrawDocument(const FAutosaveData& Data, MEditor& Editor, int32 Index)
{
    const FUIStyle& Style = LUILibrary::GetStyle();
    const FSceneBackup& Document = Data.Found->Documents[Index];
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Assets.FindAsset(Document.Asset);
    const FAssetTypeDesc* const Type = Assets.GetAssetTypes().FindDesc(Entry != nullptr ? Entry->Type : FWorldAssetTypes::Scene);
    const WUICanvasWidget Canvas(FString::Format("Recovery.{}", Index), FVector2(LUILibrary::GetDialogWidth(), LUILibrary::Scaled(RowHeight)));
    const FVector2 Size = Canvas.GetSize();
    if (Index % 2 == 1)
    {
        Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Style.Colors.RowAlt);
    }
    Canvas.FillCircle(FVector2(LUILibrary::Scaled(6.0f), Size.Y * 0.5f), LUILibrary::Scaled(2.5f), Style.Colors.Accent);
    if (Type != nullptr)
    {
        Canvas.Icon(Type->Icon, FVector2(LUILibrary::Scaled(20.0f), Size.Y * 0.5f), LUILibrary::Scaled(14.0f), LUIStylesLibrary::GetHueColor(Style, Type->Hue));
    }
    const FString Detail = FString::Format("{} \xC2\xB7 {}", FString::FormatCount(Document.Objects.Num(), "change", "changes"), Data.FoundAt);
    const float DetailWidth = LUILibrary::MeasureText(Detail, EUIFont::MonoSmall);
    const float Right = Size.X - DetailWidth - LUILibrary::Scaled(6.0f);
    {
        const MUIFontScope Font(EUIFont::MonoSmall);
        Canvas.Text(FVector2(Right, (Size.Y - LUILibrary::GetLineHeight(EUIFont::MonoSmall)) * 0.5f), Detail, Style.Colors.TextFaint);
    }
    const float Line = LUILibrary::GetLineHeight(EUIFont::Text);
    Canvas.TextInBox(FVector2(LUILibrary::Scaled(32.0f), (Size.Y - Line) * 0.5f), FVector2(Right - LUILibrary::Scaled(8.0f), (Size.Y + Line) * 0.5f), Document.Name, Style.Colors.Text);
}

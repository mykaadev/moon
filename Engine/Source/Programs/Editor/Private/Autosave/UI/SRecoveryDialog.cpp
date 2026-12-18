#include "Autosave/UI/SRecoveryDialog.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Autosave/Library/FAutosaves.h"
#include "MEditor.h"
#include "UI/Library/FUIStyles.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"
#include "World/FWorldAssetTypes.h"

void SRecoveryDialog::Draw(FAutosaveData& Data, MEditor& Editor)
{
    if (!Data.Found.IsSet() || Data.bAskLater)
    {
        return;
    }
    if (!SUI::BeginDialog(DialogId, "Moon Closed Unexpectedly"))
    {
        // It stays until it is answered, whatever else closes a dialog
        SUI::OpenConfirm(DialogId);
        return;
    }
    SUI::Message(EUITone::Warning, "This work was not saved:");
    SUI::Space(4.0f);
    for (int32 Index = 0; Index < Data.Found->Documents.Num(); ++Index)
    {
        DrawDocument(Data, Editor, Index);
    }

    // Enter restores; no key throws the work away
    SUI::Space(12.0f);
    SUI::AlignRight(SUI::GetButtonWidth("Restore Unsaved Work") + SUI::GetButtonWidth("Discard Unsaved Work") + SUI::GetItemSpacing().X);
    const bool bRestore = SUI::Button("Restore Unsaved Work", EUIButton::Primary) || SUI::IsShortcutPressed("Enter", true);
    SUI::Tooltip("Restore Unsaved Work (Enter)\nOpens what was open, with the unsaved work. The files stay as they are until you save.");
    SUI::SameLine();
    const bool bDiscard = SUI::Button("Discard Unsaved Work", EUIButton::Danger);
    SUI::Tooltip("Discard Unsaved Work\nDeletes the recovered copy. This cannot be undone.");
    const bool bLater = SUI::WasDialogClosed();
    if (bRestore || bDiscard || bLater)
    {
        SUI::CloseDialog();
    }
    SUI::EndDialog();

    if (bLater)
    {
        Data.bAskLater = true;
        SUI::Notify(EUINotify::Info, "The unsaved work is kept. Search or run Restore Unsaved Work in the top bar to see it again.");
    }
    else if (bDiscard)
    {
        FAutosaves::Discard(Data, Editor);
    }
    else if (bRestore)
    {
        if (const TResult<void> Restored = FAutosaves::Restore(Data, Editor); Restored.IsError())
        {
            SUI::Notify(EUINotify::Error, Restored.GetError().Message);
        }
    }
}

void SRecoveryDialog::DrawDocument(const FAutosaveData& Data, MEditor& Editor, int32 Index)
{
    const FUIStyle& Style = SUI::GetStyle();
    const FSceneBackup& Document = Data.Found->Documents[Index];
    const MAssetRegistry& Assets = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Assets.FindAsset(Document.Asset);
    const FAssetTypeDesc* const Type = Assets.GetAssetTypes().FindDesc(Entry != nullptr ? Entry->Type : FWorldAssetTypes::Scene);
    const SUICanvas Canvas(FString::Format("Recovery.{}", Index), FVector2(SUI::GetDialogWidth(), SUI::Scaled(RowHeight)));
    const FVector2 Size = Canvas.GetSize();
    if (Index % 2 == 1)
    {
        Canvas.FillRect(FVector2(0.0f, 0.0f), Size, Style.Colors.RowAlt);
    }
    Canvas.FillCircle(FVector2(SUI::Scaled(6.0f), Size.Y * 0.5f), SUI::Scaled(2.5f), Style.Colors.Accent);
    if (Type != nullptr)
    {
        Canvas.Icon(Type->Icon, FVector2(SUI::Scaled(20.0f), Size.Y * 0.5f), SUI::Scaled(14.0f), FUIStyles::GetHueColor(Style, Type->Hue));
    }
    const FString Detail = FString::Format("{} \xC2\xB7 {}", FString::FormatCount(Document.Objects.Num(), "change", "changes"), Data.FoundAt);
    const float DetailWidth = SUI::MeasureText(Detail, EUIFont::MonoSmall);
    const float Right = Size.X - DetailWidth - SUI::Scaled(6.0f);
    {
        const SUIFontScope Font(EUIFont::MonoSmall);
        Canvas.Text(FVector2(Right, (Size.Y - SUI::GetLineHeight(EUIFont::MonoSmall)) * 0.5f), Detail, Style.Colors.TextFaint);
    }
    const float Line = SUI::GetLineHeight(EUIFont::Text);
    Canvas.TextInBox(FVector2(SUI::Scaled(32.0f), (Size.Y - Line) * 0.5f), FVector2(Right - SUI::Scaled(8.0f), (Size.Y + Line) * 0.5f), Document.Name, Style.Colors.Text);
}

#include "SceneDialogs/UI/SSceneDialogs.h"

#include "Common/Library/FEditorFields.h"
#include "MEditor.h"
#include "Properties/Library/FProperties.h"
#include "Properties/UI/SAssetPicker.h"
#include "World/FWorldAssetTypes.h"
#include "SceneDialogs/Library/FSceneDialogs.h"
#include "UI/Widgets/SUI.h"
#include "UI/Widgets/SUICanvas.h"

SSceneDialogs::SSceneDialogs(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SSceneDialogs::Draw()
{
    if (const FString Dialog = FSceneDialogs::TakeDialogToOpen(Editor); !Dialog.IsEmpty())
    {
        SUI::OpenConfirm(Dialog);
    }
    DrawSavePrompt();
    DrawConflictPrompt();
    DrawSaveAs();
    DrawOpen();
}

void SSceneDialogs::DrawConflictPrompt()
{
    if (!SUI::BeginDialog(FSceneDialogs::ConflictPromptId, "Changed on Disk"))
    {
        return;
    }

    // The first line sets the dialog's width
    {
        const SUICanvas Width("Scene.ConflictPrompt.Width", FVector2(SUI::GetDialogWidth(), 1.0f));
    }
    const FUnsavedSummary& Conflicts = FSceneDialogs::GetConflicts(Editor);
    SUI::Message(EUITone::Warning, Conflicts.Summary);
    SUI::Space(4.0f);
    SUI::TextInFont(Conflicts.List, EUIFont::MonoSmall, EUITone::Muted);

    // No key saves over the other changes; Esc cancels
    SUI::Space(12.0f);
    SUI::AlignRight(SUI::GetButtonWidth("Overwrite with My Changes") + SUI::GetButtonWidth("Discard Mine and Reload")
        + SUI::GetButtonWidth("Cancel") + SUI::GetItemSpacing().X * 2.0f);
    const bool bSave = SUI::Button("Overwrite with My Changes", EUIButton::Danger);
    SUI::Tooltip("Overwrite with My Changes\nWrites your version; the disk changes to the objects you changed are lost.");
    SUI::SameLine();
    const bool bReload = SUI::Button("Discard Mine and Reload", EUIButton::Danger);
    SUI::Tooltip("Discard Mine and Reload\nLoads the disk version; your unsaved changes are lost.");
    SUI::SameLine();
    const bool bCancel = SUI::Button("Cancel", EUIButton::Ghost) || SUI::IsShortcutPressed("Esc", true) || SUI::WasDialogClosed();
    SUI::Tooltip("Cancel (Esc)\nKeeps your changes unsaved and does nothing to the files.");
    if (bSave || bReload || bCancel)
    {
        SUI::CloseDialog();
    }
    SUI::EndDialog();

    if (bSave)
    {
        FSceneDialogs::SaveOver(Editor);
    }
    else if (bReload)
    {
        FSceneDialogs::TakeFromDisk(Editor);
    }
    else if (bCancel)
    {
        FSceneDialogs::Cancel(Editor);
    }
}

void SSceneDialogs::DrawSaveAs()
{
    // A name, which becomes Scenes/Name
    if (!SUI::BeginDialog(FSceneDialogs::SaveAsDialogId, "Save Scene As"))
    {
        return;
    }
    SUI::TextWrapped("The scene is saved in the project's Content folder, as Scenes/Name, with one file per entity.", EUITone::Muted);
    SUI::Space(6.0f);
    SUI::SetNextWidth(SUI::GetDialogWidth());
    FString Name = FSceneDialogs::GetName(Editor);
    if (SUI::TextField("Scene.Name", Name, "Name"))
    {
        FSceneDialogs::SetName(Editor, Name);
    }
    const FSceneNameCheck Check = FSceneDialogs::CheckName(Editor);
    SUI::TextInFont(Check.Hint, EUIFont::Small, Check.Tone);
    const EUIConfirm Answer = SUI::DialogButtons("Save", EUIButton::Primary, Check.bValid);
    if (Answer == EUIConfirm::Cancelled)
    {
        FSceneDialogs::Cancel(Editor);
    }
    else if (Answer == EUIConfirm::Confirmed)
    {
        FSceneDialogs::ConfirmSaveAs(Editor);
    }
    if (Answer != EUIConfirm::Waiting)
    {
        SUI::CloseDialog();
    }
    SUI::EndDialog();
}

void SSceneDialogs::DrawOpen()
{
    // The project's scenes
    if (!SUI::BeginDialog(FSceneDialogs::OpenDialogId, "Open Scene"))
    {
        return;
    }
    const FPropertyPickerView Scenes = FProperties::DescribeAssets(FWorldAssetTypes::Scene, FSceneDialogs::GetChosen(Editor), FEditorFields::MakeContext(Editor), false);
    if (Scenes.Choices.IsEmpty())
    {
        SUI::TextWrapped("The project has no scenes yet. Save the open one with Save Scene As.", EUITone::Faint);
    }
    for (int32 Index = 0; Index < Scenes.Choices.Num(); ++Index)
    {
        if (SAssetPicker::DrawRow("SceneDialogs.Open", Scenes, Index))
        {
            FSceneDialogs::Choose(Editor, Scenes.Assets[Index]);
        }
    }
    const EUIConfirm Answer = SUI::DialogButtons("Open", EUIButton::Primary, FSceneDialogs::GetChosen(Editor).IsValid());
    if (Answer == EUIConfirm::Confirmed)
    {
        FSceneDialogs::OpenChosen(Editor);
    }
    if (Answer != EUIConfirm::Waiting)
    {
        SUI::CloseDialog();
    }
    SUI::EndDialog();
}

void SSceneDialogs::DrawSavePrompt()
{
    if (!SUI::BeginDialog(FSceneDialogs::SavePromptId, "Save Changes?"))
    {
        return;
    }

    // What would be lost: the scene and the names of its unsaved objects
    {
        const SUICanvas Width("Scene.SavePrompt.Width", FVector2(SUI::GetDialogWidth(), 1.0f));
    }
    const FUnsavedSummary Unsaved = FSceneDialogs::DescribeUnsaved(Editor);
    SUI::Message(EUITone::Warning, Unsaved.Summary);
    SUI::Space(4.0f);
    SUI::TextInFont(Unsaved.List, EUIFont::MonoSmall, EUITone::Muted);

    // Save All, Don't Save, Cancel; Enter saves and Esc cancels
    SUI::Space(12.0f);
    SUI::AlignRight(SUI::GetButtonWidth("Save All") + SUI::GetButtonWidth("Don't Save") + SUI::GetButtonWidth("Cancel")
        + SUI::GetItemSpacing().X * 2.0f);
    const bool bSave = SUI::Button("Save All", EUIButton::Primary) || SUI::IsShortcutPressed("Enter", true);
    SUI::Tooltip("Save All (Enter)\nSaves every change, then goes on.");
    SUI::SameLine();
    const bool bDiscard = SUI::Button("Don't Save", EUIButton::Danger);
    SUI::Tooltip("Don't Save\nThrows the unsaved changes away, then goes on.");
    SUI::SameLine();
    const bool bCancel = SUI::Button("Cancel", EUIButton::Ghost) || SUI::IsShortcutPressed("Esc", true) || SUI::WasDialogClosed();
    SUI::Tooltip("Cancel (Esc)\nStays here and keeps the changes unsaved.");
    if (bSave || bDiscard || bCancel)
    {
        SUI::CloseDialog();
    }
    SUI::EndDialog();

    if (bSave)
    {
        FSceneDialogs::SaveAll(Editor);
    }
    else if (bDiscard)
    {
        FSceneDialogs::Discard(Editor);
    }
    else if (bCancel)
    {
        FSceneDialogs::Cancel(Editor);
    }
}

#include "Editor/SceneDialogs/Widgets/WSceneDialogsWidget.h"

#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/SceneDialogs/Libraries/LSceneDialogsLibrary.h"
#include "EditorFramework/Properties/Libraries/LPropertiesLibrary.h"
#include "EditorFramework/Properties/Widgets/WAssetPickerWidget.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUICanvasWidget.h"
#include "World/Types/FWorldAssetTypes.h"

WSceneDialogsWidget::WSceneDialogsWidget(MEditor& InEditor)
    : Editor(InEditor)
{
}

void WSceneDialogsWidget::Draw()
{
    if (const FString Dialog = LSceneDialogsLibrary::TakeDialogToOpen(Editor); !Dialog.IsEmpty())
    {
        LUILibrary::OpenConfirm(Dialog);
    }
    DrawSavePrompt();
    DrawConflictPrompt();
    DrawSaveAs();
    DrawOpen();
}

void WSceneDialogsWidget::DrawConflictPrompt()
{
    if (!LUILibrary::BeginDialog(LSceneDialogsLibrary::ConflictPromptId, "Changed on Disk"))
    {
        return;
    }

    // The first line sets the dialog's width
    {
        const WUICanvasWidget Width("Scene.ConflictPrompt.Width", FVector2(LUILibrary::GetDialogWidth(), 1.0f));
    }
    const FUnsavedSummary& Conflicts = LSceneDialogsLibrary::GetConflicts(Editor);
    LUILibrary::Message(EUITone::Warning, Conflicts.Summary);
    LUILibrary::Space(4.0f);
    LUILibrary::TextInFont(Conflicts.List, EUIFont::MonoSmall, EUITone::Muted);

    // No key saves over the other changes; Esc cancels
    LUILibrary::Space(12.0f);
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Overwrite with My Changes") + LUILibrary::GetButtonWidth("Discard Mine and Reload")
        + LUILibrary::GetButtonWidth("Cancel") + LUILibrary::GetItemSpacing().X * 2.0f);
    const bool bSave = LUILibrary::Button("Overwrite with My Changes", EUIButton::Danger);
    LUILibrary::Tooltip("Overwrite with My Changes\nWrites your version; the disk changes to the objects you changed are lost.");
    LUILibrary::SameLine();
    const bool bReload = LUILibrary::Button("Discard Mine and Reload", EUIButton::Danger);
    LUILibrary::Tooltip("Discard Mine and Reload\nLoads the disk version; your unsaved changes are lost.");
    LUILibrary::SameLine();
    const bool bCancel = LUILibrary::Button("Cancel", EUIButton::Ghost) || LUILibrary::IsShortcutPressed("Esc", true) || LUILibrary::WasDialogClosed();
    LUILibrary::Tooltip("Cancel (Esc)\nKeeps your changes unsaved and does nothing to the files.");
    if (bSave || bReload || bCancel)
    {
        LUILibrary::CloseDialog();
    }
    LUILibrary::EndDialog();

    if (bSave)
    {
        LSceneDialogsLibrary::SaveOver(Editor);
    }
    else if (bReload)
    {
        LSceneDialogsLibrary::TakeFromDisk(Editor);
    }
    else if (bCancel)
    {
        LSceneDialogsLibrary::Cancel(Editor);
    }
}

void WSceneDialogsWidget::DrawSaveAs()
{
    // A name, which becomes Scenes/Name
    if (!LUILibrary::BeginDialog(LSceneDialogsLibrary::SaveAsDialogId, "Save Scene As"))
    {
        return;
    }
    LUILibrary::TextWrapped("The scene is saved in the project's Content folder, as Scenes/Name, with one file per entity.", EUITone::Muted);
    LUILibrary::Space(6.0f);
    LUILibrary::SetNextWidth(LUILibrary::GetDialogWidth());
    FString Name = LSceneDialogsLibrary::GetName(Editor);
    if (LUILibrary::TextField("Scene.Name", Name, "Name"))
    {
        LSceneDialogsLibrary::SetName(Editor, Name);
    }
    const FSceneNameCheck Check = LSceneDialogsLibrary::CheckName(Editor);
    LUILibrary::TextInFont(Check.Hint, EUIFont::Small, Check.Tone);
    const EUIConfirm Answer = LUILibrary::DialogButtons("Save", EUIButton::Primary, Check.bValid);
    if (Answer == EUIConfirm::Cancelled)
    {
        LSceneDialogsLibrary::Cancel(Editor);
    }
    else if (Answer == EUIConfirm::Confirmed)
    {
        LSceneDialogsLibrary::ConfirmSaveAs(Editor);
    }
    if (Answer != EUIConfirm::Waiting)
    {
        LUILibrary::CloseDialog();
    }
    LUILibrary::EndDialog();
}

void WSceneDialogsWidget::DrawOpen()
{
    // The project's scenes
    if (!LUILibrary::BeginDialog(LSceneDialogsLibrary::OpenDialogId, "Open Scene"))
    {
        return;
    }
    const FPropertyPickerView Scenes = LPropertiesLibrary::DescribeAssets(FWorldAssetTypes::Scene, LSceneDialogsLibrary::GetChosen(Editor), LEditorFieldsLibrary::MakeContext(Editor), false);
    if (Scenes.Choices.IsEmpty())
    {
        LUILibrary::TextWrapped("The project has no scenes yet. Save the open one with Save Scene As.", EUITone::Faint);
    }
    for (int32 Index = 0; Index < Scenes.Choices.Num(); ++Index)
    {
        if (WAssetPickerWidget::DrawRow("SceneDialogs.Open", Scenes, Index))
        {
            LSceneDialogsLibrary::Choose(Editor, Scenes.Assets[Index]);
        }
    }
    const EUIConfirm Answer = LUILibrary::DialogButtons("Open", EUIButton::Primary, LSceneDialogsLibrary::GetChosen(Editor).IsValid());
    if (Answer == EUIConfirm::Confirmed)
    {
        LSceneDialogsLibrary::OpenChosen(Editor);
    }
    if (Answer != EUIConfirm::Waiting)
    {
        LUILibrary::CloseDialog();
    }
    LUILibrary::EndDialog();
}

void WSceneDialogsWidget::DrawSavePrompt()
{
    if (!LUILibrary::BeginDialog(LSceneDialogsLibrary::SavePromptId, "Save Changes?"))
    {
        return;
    }

    // What would be lost: the scene and the names of its unsaved objects
    {
        const WUICanvasWidget Width("Scene.SavePrompt.Width", FVector2(LUILibrary::GetDialogWidth(), 1.0f));
    }
    const FUnsavedSummary Unsaved = LSceneDialogsLibrary::DescribeUnsaved(Editor);
    LUILibrary::Message(EUITone::Warning, Unsaved.Summary);
    LUILibrary::Space(4.0f);
    LUILibrary::TextInFont(Unsaved.List, EUIFont::MonoSmall, EUITone::Muted);

    // Save All, Don't Save, Cancel; Enter saves and Esc cancels
    LUILibrary::Space(12.0f);
    LUILibrary::AlignRight(LUILibrary::GetButtonWidth("Save All") + LUILibrary::GetButtonWidth("Don't Save") + LUILibrary::GetButtonWidth("Cancel")
        + LUILibrary::GetItemSpacing().X * 2.0f);
    const bool bSave = LUILibrary::Button("Save All", EUIButton::Primary) || LUILibrary::IsShortcutPressed("Enter", true);
    LUILibrary::Tooltip("Save All (Enter)\nSaves every change, then goes on.");
    LUILibrary::SameLine();
    const bool bDiscard = LUILibrary::Button("Don't Save", EUIButton::Danger);
    LUILibrary::Tooltip("Don't Save\nThrows the unsaved changes away, then goes on.");
    LUILibrary::SameLine();
    const bool bCancel = LUILibrary::Button("Cancel", EUIButton::Ghost) || LUILibrary::IsShortcutPressed("Esc", true) || LUILibrary::WasDialogClosed();
    LUILibrary::Tooltip("Cancel (Esc)\nStays here and keeps the changes unsaved.");
    if (bSave || bDiscard || bCancel)
    {
        LUILibrary::CloseDialog();
    }
    LUILibrary::EndDialog();

    if (bSave)
    {
        LSceneDialogsLibrary::SaveAll(Editor);
    }
    else if (bDiscard)
    {
        LSceneDialogsLibrary::Discard(Editor);
    }
    else if (bCancel)
    {
        LSceneDialogsLibrary::Cancel(Editor);
    }
}

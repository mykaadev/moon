#include "SceneDialogs/UI/SSceneDialogs.h"

#include "MEditor.h"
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
    if (!SUI::BeginDialog(FSceneDialogs::ConflictPromptId))
    {
        return;
    }

    // The first line sets the dialog's width
    {
        const SUICanvas Width("Scene.ConflictPrompt.Width", FVector2(SUI::Scaled(SUI::DialogWidth), 1.0f));
    }
    const FUnsavedSummary& Conflicts = FSceneDialogs::GetConflicts(Editor);
    SUI::Message(EUITone::Warning, "Changed on disk");
    SUI::Space(4.0f);
    SUI::TextWrapped(Conflicts.Summary, EUITone::Muted);
    SUI::Space(4.0f);
    SUI::TextInFont(Conflicts.List, EUIFont::MonoSmall, EUITone::Muted);

    // No key saves over the other changes; Esc cancels
    SUI::Space(12.0f);
    SUI::AlignRight(SUI::GetButtonWidth("Save Mine") + SUI::GetButtonWidth("Reload from Disk")
        + SUI::GetButtonWidth("Cancel") + SUI::GetItemSpacing().X * 2.0f);
    const bool bSave = SUI::Button("Save Mine", EUIButton::Danger);
    SUI::SameLine();
    const bool bReload = SUI::Button("Reload from Disk", EUIButton::Danger);
    SUI::SameLine();
    const bool bCancel = SUI::Button("Cancel", EUIButton::Ghost) || SUI::IsShortcutPressed("Esc", true);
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
    if (!SUI::BeginDialog(FSceneDialogs::SaveAsDialogId))
    {
        return;
    }
    SUI::Title("Save Scene as");
    SUI::TextWrapped("The scene is saved in the project's Content folder, as Scenes/Name, with one file per entity.", EUITone::Muted);
    SUI::Space(6.0f);
    SUI::SetNextWidth(SUI::Scaled(SUI::DialogWidth));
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
    if (!SUI::BeginDialog(FSceneDialogs::OpenDialogId))
    {
        return;
    }
    SUI::Title("Open Scene");
    const TArray<FSceneChoice> Scenes = FSceneDialogs::GetScenes(Editor);
    if (Scenes.IsEmpty())
    {
        SUI::TextWrapped("The project has no scenes yet. Save the open one with Save Scene as.", EUITone::Faint);
    }
    const FAssetId Chosen = FSceneDialogs::GetChosen(Editor);
    for (const FSceneChoice& Scene : Scenes)
    {
        if (SUI::MenuItem(Scene.Path, "", Scene.Id == Chosen))
        {
            FSceneDialogs::Choose(Editor, Scene.Id);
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
    if (!SUI::BeginDialog(FSceneDialogs::SavePromptId))
    {
        return;
    }

    // What would be lost: the scene and the names of its unsaved objects. The first line sets the dialog's width
    {
        const SUICanvas Width("Scene.SavePrompt.Width", FVector2(SUI::Scaled(SUI::DialogWidth), 1.0f));
    }
    const FUnsavedSummary Unsaved = FSceneDialogs::DescribeUnsaved(Editor);
    SUI::Message(EUITone::Warning, "Save changes before closing?");
    SUI::Space(4.0f);
    SUI::TextWrapped(Unsaved.Summary, EUITone::Muted);
    SUI::Space(4.0f);
    SUI::TextInFont(Unsaved.List, EUIFont::MonoSmall, EUITone::Muted);

    // Save All, Don't Save, Cancel; Enter saves and Esc cancels
    SUI::Space(12.0f);
    SUI::AlignRight(SUI::GetButtonWidth("Save All") + SUI::GetButtonWidth("Don't Save") + SUI::GetButtonWidth("Cancel")
        + SUI::GetItemSpacing().X * 2.0f);
    const bool bSave = SUI::Button("Save All", EUIButton::Primary) || SUI::IsShortcutPressed("Enter", true);
    SUI::SameLine();
    const bool bDiscard = SUI::Button("Don't Save", EUIButton::Danger);
    SUI::SameLine();
    const bool bCancel = SUI::Button("Cancel", EUIButton::Ghost) || SUI::IsShortcutPressed("Esc", true);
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

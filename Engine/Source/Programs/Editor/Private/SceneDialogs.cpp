#include "SceneDialogs.h"

#include "Application/Application.h"
#include "Editor.h"
#include "SceneDocument.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"

// The ids of the dialogs
static constexpr FStringView SavePromptId = "Scene.SavePrompt";
static constexpr FStringView SaveAsDialogId = "Scene.SaveAs";
static constexpr FStringView OpenDialogId = "Scene.Open";

SSceneDialogs::SSceneDialogs(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SSceneDialogs::New()
{
    Pending = EPending::New;
    AskOrRun();
}

void SSceneDialogs::Open(FStringView Reference)
{
    Pending = EPending::Open;
    PendingReference = FString(Reference);
    AskOrRun();
}

void SSceneDialogs::Quit()
{
    Pending = EPending::Quit;
    AskOrRun();
}

void SSceneDialogs::AskOrRun()
{
    if (Editor.GetScene().GetUnsavedCount() > 0)
    {
        OpenNext = FString(SavePromptId);
        return;
    }
    RunPending();
}

void SSceneDialogs::ShowOpen()
{
    const TArray<FString> Scenes = Editor.GetScene().ListScenes();
    Chosen = Scenes.IsEmpty() ? FString() : Scenes[0];
    OpenNext = FString(OpenDialogId);
}

void SSceneDialogs::SaveAll()
{
    if (Editor.GetScene().IsUntitled())
    {
        ShowSaveAs();
        return;
    }
    if (const TOptional<FCommandResult> Result = Editor.RunCommand("file.saveAll"); Result.IsSet())
    {
        SUI::Notify(EUINotify::Success, Result->Message);
        if (Pending != EPending::None)
        {
            RunPending();
        }
    }
}

void SSceneDialogs::ShowSaveAs()
{
    Name = Editor.GetScene().IsUntitled() ? FString("NewScene") : FString::Format("{}Copy", Editor.GetScene().GetName());
    OpenNext = FString(SaveAsDialogId);
}

void SSceneDialogs::Draw()
{
    if (!OpenNext.IsEmpty())
    {
        SUI::OpenConfirm(OpenNext);
        OpenNext.Clear();
    }

    DrawSavePrompt();
    const MSceneDocument& Scene = Editor.GetScene();

    // Save Scene as: a name, which becomes Scenes/Name
    if (SUI::BeginDialog(SaveAsDialogId))
    {
        SUI::Title("Save Scene as");
        SUI::TextWrapped("The scene is saved in the project's Content folder, as Scenes/Name, with one file per entity.", EUITone::Muted);
        SUI::Space(6.0f);
        SUI::SetNextWidth(SUI::Scaled(SUI::DialogWidth));
        (void)SUI::TextField("Scene.Name", Name, "Name");
        const bool bValid = MSceneDocument::ValidateName(Name).IsOk();
        SUI::TextInFont(bValid ? FString::Format("Scenes/{}", Name) : FString("Letters, digits, _ and -, starting with a letter"), EUIFont::Small, bValid ? EUITone::Faint : EUITone::Warning);
        const EUIConfirm Answer = SUI::DialogButtons("Save", EUIButton::Primary, bValid);
        if (Answer == EUIConfirm::Cancelled)
        {
            Pending = EPending::None;
        }
        if (Answer == EUIConfirm::Confirmed)
        {
            if (const TOptional<FCommandResult> Result = Editor.RunCommand("scene.saveAs", FCommandArguments().Set("name", Name)); Result.IsSet())
            {
                SUI::Notify(EUINotify::Success, Result->Message);
                if (Pending != EPending::None)
                {
                    RunPending();
                }
            }
            else
            {
                Pending = EPending::None;
            }
        }
        SUI::EndDialog();
    }

    // Open Scene: the project's scenes
    if (SUI::BeginDialog(OpenDialogId))
    {
        SUI::Title("Open Scene");
        const TArray<FString> Scenes = Scene.ListScenes();
        if (Scenes.IsEmpty())
        {
            SUI::TextWrapped("The project has no scenes yet. Save the open one with Save Scene as.", EUITone::Faint);
        }
        for (const FString& Reference : Scenes)
        {
            if (SUI::MenuItem(Reference, "", Reference == Chosen))
            {
                Chosen = Reference;
            }
        }
        if (SUI::DialogButtons("Open", EUIButton::Primary, !Chosen.IsEmpty()) == EUIConfirm::Confirmed)
        {
            Open(Chosen);
        }
        SUI::EndDialog();
    }
}

void SSceneDialogs::DrawSavePrompt()
{
    if (!SUI::BeginDialog(SavePromptId))
    {
        return;
    }

    // What would be lost: the scene and the names of its unsaved objects. The first line sets the dialog's width
    {
        const SUICanvas Width("Scene.SavePrompt.Width", {SUI::Scaled(SUI::DialogWidth), 1.0f});
    }
    MSceneDocument& Scene = Editor.GetScene();
    const TArray<FString> Names = Scene.GetUnsavedNames();
    SUI::Message(EUITone::Warning, "Save changes before closing?");
    SUI::Space(4.0f);
    SUI::TextWrapped(FString::Format("{} {} in {} {} unsaved changes.", Names.Num(), Names.Num() == 1 ? "object" : "objects", Scene.GetName(), Names.Num() == 1 ? "has" : "have"), EUITone::Muted);
    FString List = Scene.IsUntitled() ? FString("Untitled ") : FString::Format("{}  ", Scene.GetReference());
    for (int32 Index = 0; Index < Names.Num() && Index < 6; ++Index)
    {
        List.Append(FString::Format("{}{}", Index == 0 ? "" : ", ", Names[Index]));
    }
    List.Append(Names.Num() > 6 ? FString::Format(" and {} more", Names.Num() - 6) : FString());
    SUI::Space(4.0f);
    SUI::TextInFont(List, EUIFont::MonoSmall, EUITone::Muted);

    // Save All, Don't Save, Cancel; Enter saves and Esc cancels
    SUI::Space(12.0f);
    SUI::AlignRight(SUI::GetButtonWidth("Save all") + SUI::GetButtonWidth("Don't Save") + SUI::GetButtonWidth("Cancel") + SUI::GetItemSpacing().X * 2.0f);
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
        SaveAll();
    }
    else if (bDiscard)
    {
        RunPending();
    }
    else if (bCancel)
    {
        Pending = EPending::None;
    }
}

void SSceneDialogs::RunPending()
{
    const EPending What = Pending;
    Pending = EPending::None;
    if (What == EPending::New)
    {
        Editor.RunCommand("scene.new", FCommandArguments().Set("discard", "true"));
    }
    else if (What == EPending::Quit)
    {
        Editor.GetApplication().RequestExit();
    }
    else if (What == EPending::Open)
    {
        if (const TOptional<FCommandResult> Result = Editor.RunCommand("scene.open", FCommandArguments().Set("scene", PendingReference).Set("discard", "true")); Result.IsSet())
        {
            SUI::Notify(EUINotify::Info, Result->Message);
        }
    }
}

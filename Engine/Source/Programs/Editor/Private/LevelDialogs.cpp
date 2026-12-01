#include "LevelDialogs.h"

#include "Application/Application.h"
#include "Editor.h"
#include "LevelDocument.h"
#include "UI/UI.h"
#include "UI/UICanvas.h"

// The ids of the dialogs
static constexpr FStringView SavePromptId = "Level.SavePrompt";
static constexpr FStringView SaveAsDialogId = "Level.SaveAs";
static constexpr FStringView OpenDialogId = "Level.Open";

SLevelDialogs::SLevelDialogs(MEditor& InEditor)
    : Editor(InEditor)
{
}

void SLevelDialogs::New()
{
    Pending = EPending::New;
    AskOrRun();
}

void SLevelDialogs::Open(FStringView Reference)
{
    Pending = EPending::Open;
    PendingReference = FString(Reference);
    AskOrRun();
}

void SLevelDialogs::Quit()
{
    Pending = EPending::Quit;
    AskOrRun();
}

void SLevelDialogs::AskOrRun()
{
    if (Editor.GetLevel().GetUnsavedCount() > 0)
    {
        OpenNext = FString(SavePromptId);
        return;
    }
    RunPending();
}

void SLevelDialogs::ShowOpen()
{
    const TArray<FString> Levels = Editor.GetLevel().ListLevels();
    Chosen = Levels.IsEmpty() ? FString() : Levels[0];
    OpenNext = FString(OpenDialogId);
}

void SLevelDialogs::SaveAll()
{
    if (Editor.GetLevel().IsUntitled())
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

void SLevelDialogs::ShowSaveAs()
{
    Name = Editor.GetLevel().IsUntitled() ? FString("NewLevel") : FString::Format("{}Copy", Editor.GetLevel().GetName());
    OpenNext = FString(SaveAsDialogId);
}

void SLevelDialogs::Draw()
{
    if (!OpenNext.IsEmpty())
    {
        SUI::OpenConfirm(OpenNext);
        OpenNext.Clear();
    }

    DrawSavePrompt();
    const MLevelDocument& Level = Editor.GetLevel();

    // Save Level as: a name, which becomes Levels/Name
    if (SUI::BeginDialog(SaveAsDialogId))
    {
        SUI::Title("Save Level as");
        SUI::TextWrapped("The level is saved in the project's Content folder, as Levels/Name, with one file per entity.", EUITone::Muted);
        SUI::Space(6.0f);
        SUI::SetNextWidth(SUI::Scaled(SUI::DialogWidth));
        (void)SUI::TextField("Level.Name", Name, "Name");
        const bool bValid = MLevelDocument::ValidateName(Name).IsOk();
        SUI::TextInFont(bValid ? FString::Format("Levels/{}", Name) : FString("Letters, digits, _ and -, starting with a letter"), EUIFont::Small, bValid ? EUITone::Faint : EUITone::Warning);
        const EUIConfirm Answer = SUI::DialogButtons("Save", EUIButton::Primary, bValid);
        if (Answer == EUIConfirm::Cancelled)
        {
            Pending = EPending::None;
        }
        if (Answer == EUIConfirm::Confirmed)
        {
            if (const TOptional<FCommandResult> Result = Editor.RunCommand("level.saveAs", FCommandArguments().Set("name", Name)); Result.IsSet())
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

    // Open Level: the project's levels
    if (SUI::BeginDialog(OpenDialogId))
    {
        SUI::Title("Open Level");
        const TArray<FString> Levels = Level.ListLevels();
        if (Levels.IsEmpty())
        {
            SUI::TextWrapped("The project has no levels yet. Save the open one with Save Level as.", EUITone::Faint);
        }
        for (const FString& Reference : Levels)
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

void SLevelDialogs::DrawSavePrompt()
{
    if (!SUI::BeginDialog(SavePromptId))
    {
        return;
    }

    // What would be lost: the level and the names of its unsaved objects. The first line sets the dialog's width
    {
        const SUICanvas Width("Level.SavePrompt.Width", {SUI::Scaled(SUI::DialogWidth), 1.0f});
    }
    MLevelDocument& Level = Editor.GetLevel();
    const TArray<FString> Names = Level.GetUnsavedNames();
    SUI::Message(EUITone::Warning, "Save changes before closing?");
    SUI::Space(4.0f);
    SUI::TextWrapped(FString::Format("{} {} in {} {} unsaved changes.", Names.Num(), Names.Num() == 1 ? "object" : "objects", Level.GetName(), Names.Num() == 1 ? "has" : "have"), EUITone::Muted);
    FString List = Level.IsUntitled() ? FString("Untitled ") : FString::Format("{}  ", Level.GetReference());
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

void SLevelDialogs::RunPending()
{
    const EPending What = Pending;
    Pending = EPending::None;
    if (What == EPending::New)
    {
        Editor.RunCommand("level.new", FCommandArguments().Set("discard", "true"));
    }
    else if (What == EPending::Quit)
    {
        Editor.GetApplication().RequestExit();
    }
    else if (What == EPending::Open)
    {
        if (const TOptional<FCommandResult> Result = Editor.RunCommand("level.open", FCommandArguments().Set("level", PendingReference).Set("discard", "true")); Result.IsSet())
        {
            SUI::Notify(EUINotify::Info, Result->Message);
        }
    }
}

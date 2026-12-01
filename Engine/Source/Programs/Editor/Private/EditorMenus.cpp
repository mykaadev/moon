#include "EditorMenus.h"

#include "Editor.h"
#include "Transactions.h"
#include "UI/UI.h"

void SEditorMenus::Header(FStringView Text)
{
    SUI::TextInFont(Text, EUIFont::Small, EUITone::Faint);
    SUI::Separator();
}

bool SEditorMenus::Command(MEditor& Editor, FStringView Id, const FCommandArguments& Arguments, FStringView Label, EUITone Tone)
{
    const FCommandDesc* const Desc = Editor.GetCommands().Find(Id);
    if (Desc == nullptr)
    {
        return false;
    }
    const bool bCanRun = !Desc->CanRun || Desc->CanRun();
    const bool bChosen = SUI::ToneMenuItem(Label.IsEmpty() ? FStringView(Desc->Title) : Label, Desc->Shortcut, Tone, bCanRun);
    if (!bCanRun)
    {
        SUI::Tooltip(Editor.IsPlaying() ? "Not while the game plays: press Stop first" : "This cannot run now");
    }
    else
    {
        SUI::Tooltip(FString::Format("{}\ncommand: {}", Desc->Description, Id));
    }
    if (!bChosen)
    {
        return false;
    }

    // A command that only answers, such as one that lists references, shows its answer
    const TOptional<FCommandResult> Result = Editor.RunCommand(Id, Arguments);
    if (Result.IsSet() && !Desc->bUndoable && !Result->Message.IsEmpty())
    {
        SUI::Notify(EUINotify::Info, Result->Message);
    }
    return Result.IsSet();
}

bool SEditorMenus::Commands(MEditor& Editor, FStringView Id, FStringView Label, TArrayView<const FString> Lines)
{
    const FCommandDesc* const Desc = Editor.GetCommands().Find(Id);
    const bool bCanRun = Desc == nullptr || !Desc->CanRun || Desc->CanRun();
    if (!SUI::MenuItem(Label, "", false, bCanRun))
    {
        if (!bCanRun)
        {
            SUI::Tooltip("Not while the game plays: press Stop first");
        }
        return false;
    }

    // One transaction, so one undo takes back every line
    const FScopedTransaction Transaction(Editor.GetTransactions(), Label, EChangeSource::Editor);
    for (const FString& Line : Lines)
    {
        const TResult<FCommandResult> Result = Editor.GetCommands().RunLine(Line, EChangeSource::Editor);
        if (Result.IsError())
        {
            SUI::Notify(EUINotify::Warning, Result.GetError().Message);
            return false;
        }
    }
    return true;
}

void SEditorMenus::Unavailable(FStringView Label, FStringView Why, FStringView Shortcut)
{
    (void)SUI::MenuItem(Label, Shortcut, false, false);
    SUI::Tooltip(Why);
}

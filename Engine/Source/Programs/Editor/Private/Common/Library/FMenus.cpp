#include "Common/Library/FMenus.h"
#include "Transactions/MScopedTransaction.h"

#include "Application/MApplication.h"
#include "Commands/Library/FAssetCommands.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetManager.h"
#include "MEditor.h"
#include "FileSystem/Library/FPath.h"
#include "Transactions/MTransactions.h"
#include "UI/Widgets/SUI.h"

FMenuItem FMenus::Command(MEditor& Editor, FStringView Id, const MCommandArguments& Arguments, FStringView Label, EUITone Tone)
{
    FMenuItem Item{.Kind = EMenuItemKind::Command, .Label = FString(Label), .Tone = Tone, .CommandId = FString(Id), .Arguments = Arguments};
    const FCommandDesc* const Desc = Editor.GetCommands().Find(Id);
    if (Desc == nullptr)
    {
        Item.bEnabled = false;
        Item.Tooltip = FString::Format("No command has the id {}", Id);
        return Item;
    }
    Item.Label = Label.IsEmpty() ? Desc->Title : FString(Label);
    Item.Shortcut = Desc->Shortcut;
    Item.bEnabled = !Desc->CanRun || Desc->CanRun();
    Item.Tooltip = Item.bEnabled ? FString::Format("{}\ncommand: {}", Desc->Description, Id) : FString(Editor.IsPlaying() ? FStringView("Not while the game plays: press Stop first") : FStringView("This cannot run now"));
    return Item;
}

FMenuItem FMenus::Lines(MEditor& Editor, FStringView Id, FStringView Label, TArrayView<const FString> Lines)
{
    const FCommandDesc* const Desc = Editor.GetCommands().Find(Id);
    FMenuItem Item{.Kind = EMenuItemKind::Lines, .Label = FString(Label)};
    Item.bEnabled = Desc == nullptr || !Desc->CanRun || Desc->CanRun();
    for (const FString& Line : Lines)
    {
        Item.Lines.Add(Line);
    }
    Item.Tooltip = Item.bEnabled ? FString::Join(Item.Lines, "\n") : FString("Not while the game plays: press Stop first");
    return Item;
}

FMenuItem FMenus::Action(FStringView Label, int32 Action, bool bChecked, bool bEnabled, FStringView Value)
{
    return {.Kind = EMenuItemKind::Action, .Label = FString(Label), .bEnabled = bEnabled, .bChecked = bChecked, .Action = Action, .Value = FString(Value)};
}

FMenuItem FMenus::Unavailable(FStringView Label, FStringView Why, FStringView Shortcut)
{
    return {.Kind = EMenuItemKind::Unavailable, .Label = FString(Label), .Shortcut = FString(Shortcut), .Tooltip = FString(Why), .bEnabled = false};
}

FMenuItem FMenus::Header(FStringView Text)
{
    return {.Kind = EMenuItemKind::Header, .Label = FString(Text)};
}

FMenuItem FMenus::Section(FStringView Text)
{
    return {.Kind = EMenuItemKind::Section, .Label = FString(Text)};
}

FMenuItem FMenus::Separator()
{
    return {.Kind = EMenuItemKind::Separator};
}

FMenuItem FMenus::Note(FStringView Text)
{
    return {.Kind = EMenuItemKind::Note, .Label = FString(Text)};
}

FMenuItem FMenus::SubmenuBegin(FStringView Label, bool bEnabled)
{
    return {.Kind = EMenuItemKind::SubmenuBegin, .Label = FString(Label), .bEnabled = bEnabled};
}

FMenuItem FMenus::SubmenuEnd()
{
    return {.Kind = EMenuItemKind::SubmenuEnd};
}

FMenuItem FMenus::Field(FStringView Hint, FStringView Value, int32 Action, bool bSameLine)
{
    return {.Kind = EMenuItemKind::Field, .Label = FString(Hint), .Action = Action, .Value = FString(Value), .bSameLine = bSameLine};
}

void FMenus::AddPrefabs(TArray<FMenuItem>& Items, MEditor& Editor, FStringView Where)
{
    // The project's prefabs; one placed runs prefab.place with Where, as one undo step named after it
    const MAssetRegistry& Registry = Editor.GetApplication().GetAssets().GetRegistry();
    int32 Count = 0;
    for (const FAssetEntry& Entry : Registry.GetEntries())
    {
        if (Entry.Type != EAssetType::Prefab)
        {
            continue;
        }
        ++Count;
        const FString Line = FString::Format("prefab.place --prefab={} {}", Entry.Id.ToString(), Where);
        FMenuItem Item = Lines(Editor, "prefab.place", FPath::GetDirectory(FAssetCommands::GetContentPath(Entry, Registry)), TArrayView<const FString>(&Line, 1));
        Item.Value = FString::Format("Place {}", FPath::GetBaseFileName(Entry.SourcePath));
        Items.Add(MoveTemp(Item));
    }
    if (Count == 0)
    {
        Items.Add(Unavailable("No prefabs yet", "Make one with Prefab \xE2\x86\x92 Make Prefab from This on an entity"));
    }
}

FMenuItem FMenus::Paste(MEditor& Editor, FStringView Label, FStringView Parent)
{
    if (!SUI::GetClipboard().StartsWith("# Moon entities"))
    {
        return Unavailable(Label, "The clipboard holds no entities: copy some first", "Ctrl V");
    }
    MCommandArguments Arguments;
    if (!Parent.IsEmpty())
    {
        Arguments.Set("parent", Parent);
    }
    return Command(Editor, "edit.paste", Arguments, Label);
}

FMenus::FRunResult FMenus::Run(MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Kind == EMenuItemKind::Command)
    {
        // A command that only answers, such as one that lists references, shows its answer
        const FCommandDesc* const Desc = Editor.GetCommands().Find(Item.CommandId);
        const TOptional<FCommandResult> Result = Editor.RunCommand(Item.CommandId, Item.Arguments);
        if (Result.IsSet() && Desc != nullptr && !Desc->bUndoable && !Result->Message.IsEmpty())
        {
            return {.Message = Result->Message, .Kind = EUINotify::Info};
        }
        return {};
    }
    if (Item.Kind == EMenuItemKind::Lines)
    {
        // One transaction, so one undo takes back every line; its title is the item's value when it has one
        const MScopedTransaction Transaction(Editor.GetTransactions(), Item.Value.IsEmpty() ? Item.Label : Item.Value, EChangeSource::Editor);
        for (const FString& Line : Item.Lines)
        {
            const TResult<FCommandResult> Result = Editor.GetCommands().RunLine(Line, EChangeSource::Editor);
            if (Result.IsError())
            {
                return {.Message = Result.GetError().Message, .Kind = EUINotify::Warning};
            }
        }
    }
    return {};
}

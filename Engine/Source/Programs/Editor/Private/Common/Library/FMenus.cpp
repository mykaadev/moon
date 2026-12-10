#include "Common/Library/FMenus.h"
#include "Transactions/MScopedTransaction.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "Common/Library/FAssetPlacement.h"
#include "Components/Data/Components.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Rendering/MRenderAssets.h"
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
    Item.Tooltip = Item.bEnabled
        ? FString::Format("{}\ncommand: {}", Desc->Description, Id)
        : FString(Editor.IsPlaying() ? FStringView("Not while the game plays: press Stop first")
                                     : FStringView("This cannot run now"));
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

FMenuItem FMenus::BrowseToAsset(MEditor& Editor, MEntity Entity)
{
    const FCommandDesc* const Desc = Editor.GetCommands().Find("content.browse");
    const FStringView Keys = Desc != nullptr ? FStringView(Desc->Shortcut) : FStringView();
    const TResult<FAssetId> Asset = FAssetPlacement::FindAssetOf(Entity);
    if (Asset.IsError())
    {
        return Unavailable(Desc != nullptr ? FStringView(Desc->Title) : FStringView("Browse to Asset"), Asset.GetError().Message, Keys);
    }
    return Command(Editor, "content.browse", MCommandArguments().Set("asset", Asset->ToString()));
}

FMenuItem FMenus::Unavailable(FStringView Label, FStringView Why, FStringView Shortcut)
{
    return {.Kind = EMenuItemKind::Unavailable,
        .Label = FString(Label),
        .Shortcut = FString(Shortcut),
        .Tooltip = FString(Why),
        .bEnabled = false};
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

void FMenus::AddPrefabs(TArray<FMenuItem>& Items, MEditor& Editor, FStringView Where)
{
    // The project's prefabs; one placed runs prefab.place with Where, as one undo step named after it
    const MAssetRegistry& Registry = Editor.GetApplication().GetAssetRegistry();
    int32 Count = 0;
    for (const FAssetEntry& Entry : Registry.GetEntries())
    {
        if (Entry.Type != EAssetType::Prefab)
        {
            continue;
        }
        ++Count;
        const FString Line = FString::Format("prefab.place --prefab={} {}", Entry.Id.ToString(), Where);
        FMenuItem Item = Lines(Editor, "prefab.place",
            MAssetRegistry::GetDisplayName(Entry), TArrayView<const FString>(&Line, 1));
        Item.Value = FString::Format("Place {}", MAssetRegistry::GetDisplayName(Entry));
        Item.Tooltip = Registry.GetDisplayPath(Entry);
        Items.Add(MoveTemp(Item));
    }
    if (Count == 0)
    {
        Items.Add(Unavailable("No prefabs yet", "Make one with Prefab \xE2\x86\x92 Make Prefab from This on an entity"));
    }
}

FMenuItem FMenus::Paste(MEditor& Editor)
{
    if (!SUI::GetClipboard().StartsWith("# Moon entities"))
    {
        return Unavailable("Paste", "The clipboard holds no entities: copy some first", "Ctrl V");
    }
    return Command(Editor, "edit.paste");
}

void FMenus::AddEditPrefab(TArray<FMenuItem>& Items, MEditor& Editor, MEntity Entity)
{
    const FPrefabLinkComponent* const Link = Entity.IsValid() ? Entity.Find<FPrefabLinkComponent>() : nullptr;
    const FAssetEntry* const Prefab = Link != nullptr ? Editor.GetApplication().GetAssetRegistry().Find(Link->Prefab) : nullptr;
    if (Prefab != nullptr && Prefab->Type == EAssetType::Prefab)
    {
        Items.Add(Command(Editor, "prefab.edit", MCommandArguments().Set("prefab", Link->Prefab.ToString()),
            FString::Format("Edit {}", FPath::GetBaseFileName(Prefab->SourcePath))));
    }
}

FMenuItem FMenus::ForSelection(FMenuItem Item, bool bSelected)
{
    if (!bSelected)
    {
        Item.bEnabled = false;
        Item.Tooltip = "Select an entity first.";
    }
    return Item;
}

void FMenus::AddPrefabItems(TArray<FMenuItem>& Items, MEditor& Editor, MEntity Entity, bool bCanMake)
{
    const MCommandArguments OnEntity = MCommandArguments().Set("entity", FWorldCommands::GetReference(Entity));
    if (Entity.Has<FPrefabLinkComponent>())
    {
        Items.Add(Command(Editor, "prefab.unpack", OnEntity));
    }
    else if (bCanMake && MPrefabLibrary::IsSavedAsObject(Entity))
    {
        Items.Add(Command(Editor, "prefab.create", OnEntity));
    }
}

void FMenus::AddExtensions(TArray<FMenuItem>& Items, MEditor& Editor, FStringView Menu, const MCommandArguments& Subject)
{
    const TArray<const FCommandDesc*> Added = Editor.GetCommands().GetMenuCommands(Menu);
    bool bFirst = true;
    for (const FCommandDesc* const Desc : Added)
    {
        // Only the values of the subject that the command takes, so the arguments pass its checks; an input it needs
        // and the menu cannot give leaves the item out
        MCommandArguments Arguments;
        FString Missing;
        for (const FCommandInput& Input : Desc->Inputs)
        {
            bool bGiven = false;
            for (const FCommandArgument& Value : Subject.GetValues())
            {
                if (Input.Name == Value.Name)
                {
                    Arguments.Set(Value.Name, Value.Value);
                    bGiven = true;
                }
            }
            if (Input.bRequired && !bGiven && Missing.IsEmpty())
            {
                Missing = Input.Name;
            }
        }
        if (!Missing.IsEmpty())
        {
            continue;
        }
        if (bFirst)
        {
            Items.Add(Separator());
            bFirst = false;
        }
        FMenuItem Item = Command(Editor, Desc->Id, Arguments);
        Item.Badge = "plugin";
        Items.Add(MoveTemp(Item));
    }
}

FRunResult FMenus::Run(MEditor& Editor, const FMenuItem& Item)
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
        const MScopedTransaction Transaction(
            Editor.GetTransactions(), Item.Value.IsEmpty() ? Item.Label : Item.Value, EChangeSource::Editor);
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

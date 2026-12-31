#include "EditorFramework/Menus/Libraries/LMenusLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Transactions/Objects/MScopedTransaction.h"
#include "Authoring/Transactions/Objects/MTransactions.h"
#include "Core/Commands/Libraries/LCommandTablesLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Components/CPrefabLinkComponent.h"
#include "World/Prefabs/Subsystems/SPrefabLibrarySubsystem.h"
#include "World/Types/FWorldAssetTypes.h"

FMenuItem LMenusLibrary::Command(IEditorContext& Editor, FStringView Id, const FCommandArguments& Arguments, FStringView Label, EUITone Tone)
{
    FMenuItem Item = FMenuItem(EMenuItemType::Command, Label);
    Item.Tone = Tone;
    Item.CommandId = FString(Id);
    Item.Arguments = Arguments;
    const FCommandDesc* const Desc = Editor.GetCommands().FindCommand(Id);
    if (Desc == nullptr)
    {
        Item.bEnabled = false;
        Item.Tooltip = FString::Format("No command has the id {}", Id);
        return Item;
    }
    Item.Label = Label.IsEmpty() ? Desc->Title : FString(Label);
    Item.Shortcut = Desc->Shortcut;
    Item.bEnabled = !Desc->CanRun || Desc->CanRun();
    Item.Tooltip = Desc->Description;
    if (!Item.bEnabled)
    {
        Item.Tooltip = Desc->RunsWhen.IsEmpty() ? FString("This cannot run now") : FString::Format("Works only {}", Desc->RunsWhen);
    }
    return Item;
}

FMenuItem LMenusLibrary::Lines(IEditorContext& Editor, FStringView Id, FStringView Label, TArrayView<const FString> Lines)
{
    const FCommandDesc* const Desc = Editor.GetCommands().FindCommand(Id);
    FMenuItem Item = FMenuItem(EMenuItemType::Lines, Label);
    Item.bEnabled = Desc == nullptr || !Desc->CanRun || Desc->CanRun();
    for (const FString& Line : Lines)
    {
        Item.Lines.Add(Line);
    }
    Item.Tooltip = Item.bEnabled ? FString::Join(Item.Lines, "\n") : FString("Not while the game plays: press Stop first");
    return Item;
}

FMenuItem LMenusLibrary::BrowseToAsset(IEditorContext& Editor, const TResult<FAssetId>& Asset)
{
    const FCommandDesc* const Desc = Editor.GetCommands().FindCommand("content.browse");
    const FStringView Keys = Desc != nullptr ? FStringView(Desc->Shortcut) : FStringView();
    if (Asset.IsError())
    {
        return Unavailable(Desc != nullptr ? FStringView(Desc->Title) : FStringView("Show in Content Browser"), Asset.GetError().Message, Keys);
    }
    return Command(Editor, "content.browse", FCommandArguments().SetArgument("asset", Asset->ToString()));
}

FMenuItem LMenusLibrary::Unavailable(FStringView Label, FStringView Why, FStringView Shortcut)
{
    FMenuItem Item = FMenuItem(EMenuItemType::Unavailable, Label);
    Item.Shortcut = FString(Shortcut);
    Item.Tooltip = FString(Why);
    Item.bEnabled = false;
    return Item;
}

FMenuItem LMenusLibrary::Header(FStringView Text)
{
    return FMenuItem(EMenuItemType::Header, Text);
}

FMenuItem LMenusLibrary::Section(FStringView Text)
{
    return FMenuItem(EMenuItemType::Section, Text);
}

FMenuItem LMenusLibrary::FoldBegin(FStringView Label, FStringView State)
{
    FMenuItem Item = FMenuItem(EMenuItemType::FoldBegin, Label);
    Item.Value = FString(State);
    return Item;
}

FMenuItem LMenusLibrary::FoldEnd()
{
    return FMenuItem(EMenuItemType::FoldEnd);
}

FMenuItem LMenusLibrary::Separator()
{
    return FMenuItem(EMenuItemType::Separator);
}

FMenuItem LMenusLibrary::Note(FStringView Text)
{
    return FMenuItem(EMenuItemType::Note, Text);
}

FMenuItem LMenusLibrary::SubmenuBegin(FStringView Label, bool bEnabled)
{
    FMenuItem Item = FMenuItem(EMenuItemType::SubmenuBegin, Label);
    Item.bEnabled = bEnabled;
    return Item;
}

FMenuItem LMenusLibrary::SubmenuEnd()
{
    return FMenuItem(EMenuItemType::SubmenuEnd);
}

void LMenusLibrary::AddPrefabs(TArray<FMenuItem>& Items, IEditorContext& Editor, FStringView Where)
{
    // The project's prefabs; one placed runs prefab.place with Where, as one undo step named after it
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    int32 Count = 0;
    for (const FAssetEntry& Entry : Registry.GetEntries())
    {
        if (Entry.Type != FWorldAssetTypes::Prefab)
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
        Items.Add(Unavailable("No prefabs yet", "Make one with Prefab \xE2\x86\x92 Make Prefab on an entity"));
    }
}

FMenuItem LMenusLibrary::Paste(IEditorContext& Editor)
{
    if (!LUILibrary::GetClipboard().StartsWith("# Moon entities"))
    {
        return Unavailable("Paste", "The clipboard holds no entities: copy some first", "Ctrl V");
    }
    return Command(Editor, "edit.paste");
}

void LMenusLibrary::AddEditPrefab(TArray<FMenuItem>& Items, IEditorContext& Editor, FEntity Entity)
{
    const CPrefabLinkComponent* const Link = Entity.IsValid() ? Entity.FindComponent<CPrefabLinkComponent>() : nullptr;
    const FAssetEntry* const Prefab = Link != nullptr ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Link->Prefab) : nullptr;
    if (Prefab != nullptr && Prefab->Type == FWorldAssetTypes::Prefab)
    {
        Items.Add(Command(Editor, "prefab.edit", FCommandArguments().SetArgument("prefab", Link->Prefab.ToString()),
            FString::Format("Edit {}", LPathLibrary::GetBaseFileName(Prefab->File))));
    }
}

FMenuItem LMenusLibrary::ForSelection(FMenuItem Item, bool bSelected)
{
    if (!bSelected)
    {
        Item.bEnabled = false;
        Item.Tooltip = "Select an entity first.";
    }
    return Item;
}

void LMenusLibrary::AddPrefabItems(TArray<FMenuItem>& Items, IEditorContext& Editor, FEntity Entity, bool bCanMake)
{
    const FCommandArguments OnEntity = FCommandArguments().SetArgument("entity", LWorldCommandsLibrary::GetReference(Entity));
    if (Entity.HasComponent<CPrefabLinkComponent>())
    {
        Items.Add(Command(Editor, "prefab.unpack", OnEntity));
    }
    else if (bCanMake && SPrefabLibrarySubsystem::IsSavedAsObject(Entity))
    {
        Items.Add(Command(Editor, "prefab.create", OnEntity));
    }
}

void LMenusLibrary::AddExtensions(TArray<FMenuItem>& Items, IEditorContext& Editor, FStringView Menu, const FCommandArguments& Subject)
{
    const TArray<const FCommandDesc*> Added = Editor.GetCommands().GetMenuCommands(Menu);
    bool bFirst = true;
    for (const FCommandDesc* const Desc : Added)
    {
        // Passes only the subject values the command takes; a missing needed input drops the item
        FCommandArguments Arguments;
        FString Missing;
        for (const FCommandInput& Input : Desc->Inputs)
        {
            bool bGiven = false;
            for (const FCommandArgument& Value : Subject.GetValues())
            {
                if (Input.Name == Value.Name)
                {
                    Arguments.SetArgument(Value.Name, Value.Value);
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
        Item.Badge = Desc->bBuiltIn ? "" : "plugin";
        Items.Add(MoveTemp(Item));
    }
}

TResult<FString> LMenusLibrary::Run(IEditorContext& Editor, const FMenuItem& Item)
{
    if (Item.Type == EMenuItemType::Command)
    {
        // A command that only answers, such as one that lists references, shows its answer
        const FCommandDesc* const Desc = Editor.GetCommands().FindCommand(Item.CommandId);
        const TOptional<FCommandResult> Result = Editor.RunCommand(Item.CommandId, Item.Arguments);
        if (Result.IsSet() && Desc != nullptr && !Desc->bUndoable)
        {
            return LCommandTablesLibrary::GetText(*Result);
        }
        return FString();
    }
    if (Item.Type == EMenuItemType::Lines)
    {
        // One transaction, so one undo takes back every line
        const MScopedTransaction Transaction(
            Editor.GetTransactions(), Item.Value.IsEmpty() ? Item.Label : Item.Value, EChangeSource::Editor);
        for (const FString& Line : Item.Lines)
        {
            ENGINE_RETURN_IF_ERROR(Editor.GetCommands().RunLine(Line, EChangeSource::Editor));
        }
    }
    return FString();
}

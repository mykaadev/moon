#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"
#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserStepsLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Types/FEditorMenus.h"
#include "UI/Libraries/LUILibrary.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

TResult<FString> LContentBrowserLibrary::Open(MEditor& Editor, FAssetId Id)
{
    // Every type opens the same way; placing is a drag or Place in Scene
    const FAssetEntry* const Found = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Id);
    return Found != nullptr ? LContentBrowserStepsLibrary::OpenAsset(Editor, *Found) : TResult<FString>(FString());
}

TResult<FString> LContentBrowserLibrary::Open(FContentBrowserData& Data, MEditor& Editor, const FContentTileView& Tile)
{
    if (Tile.Id.IsValid())
    {
        return Open(Editor, Tile.Id);
    }
    ShowFolder(Data, Tile.Folder);
    return FString();
}

TArray<FMenuItem> LContentBrowserLibrary::BuildAssetMenu(const FContentBrowserData& Data, MEditor& Editor, bool bGround)
{
    TArray<FMenuItem> Items;
    const bool bCanEdit = !Editor.IsPlaying();
    const TArray<FContentKeyView> Keys = GetKeys(Editor);
    const auto Add = [&Items, &Keys](FStringView Label, EContentAction Action, bool bEnabled, FStringView Tooltip = {})
    {
        FMenuItem Item = LMenusLibrary::Action(Label, Action, false, bEnabled, {}, Tooltip);
        const FContentKeyView* const Key = Keys.FindByPredicate([Action](const FContentKeyView& Each)
        {
            return Each.Action == Action;
        });
        Item.Shortcut = Key != nullptr ? Key->Keys : FString();
        Items.Add(MoveTemp(Item));
    };
    if (bGround)
    {
        const bool bOwn = bCanEdit && LContentBrowserStepsLibrary::IsInFolder(Data.Folder, LContentBrowserStepsLibrary::ProjectRoot);
        AddNewItems(Items, Data, Editor);
        Add("Import\xE2\x80\xA6", EContentAction::Import, bCanEdit, "Copies files into this folder as new assets.");
        Items.Add(LMenusLibrary::Separator());
        Add("Paste", EContentAction::Paste, bOwn, "Copies the assets on the clipboard here, or moves the ones that were cut");
        Add("Select All", EContentAction::SelectAll, true);
        Items.Add(LMenusLibrary::Separator());
        Add("Undo File Change", EContentAction::Undo, Editor.GetCommands().CanRun("asset.undo"),
            "Takes back the last import, rename, move or delete in Content.");
        Add("Redo File Change", EContentAction::Redo, Editor.GetCommands().CanRun("asset.redo"),
            "Does again the last file change that was undone.");
        Items.Add(LMenusLibrary::Separator());
        Add("Show in File Manager", EContentAction::ShowInFileManager, true);
        return Items;
    }

    // Opening and placing are for one asset
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    const bool bFolder = !Data.SelectedFolder.IsEmpty();
    const bool bOne = bFolder || Data.SelectedAssets.Num() == 1;
    if (Entry == nullptr && !bFolder)
    {
        return Items;
    }
    const TResult<void> CanChange = LContentBrowserStepsLibrary::CheckCanChange(Data, Editor);
    const auto Explain = [&CanChange](FStringView Text)
    {
        return CanChange.IsError() ? CanChange.GetError().Message : FString(Text);
    };
    const bool bChanges = bCanEdit && CanChange.IsOk();
    if (bFolder)
    {
        Add("Open", EContentAction::Open, true);
        Items.Add(LMenusLibrary::Separator());
    }
    else if (bOne)
    {
        AddOpenItems(Items, Editor, *Entry, bChanges, Explain("Stop playing to open it."));
        Items.Add(LMenusLibrary::Separator());
    }
    else
    {
        Add("Edit Together", EContentAction::EditTogether, true, "Shows the properties they share; a change goes to all of them.");
        Items.Add(LMenusLibrary::Separator());
    }

    // Changing, finding, and the delete last
    Add("Rename", EContentAction::Rename, bChanges && bOne, Explain(bFolder ? "Renames the folder; every reference keeps working." : "Renames the file; every reference keeps working."));
    Add("Move\xE2\x80\xA6", EContentAction::Move, bChanges, Explain("Picks a folder to move it to; every reference keeps working."));
    if (!bFolder)
    {
        Add("Duplicate", EContentAction::Duplicate, bCanEdit, "Makes a copy beside it, named _2.");
        Add("Cut", EContentAction::Cut, bChanges, Explain("Paste then moves it to the folder that shows"));
        Add("Copy", EContentAction::Copy, true);
    }
    if (Entry != nullptr && bOne && !LSceneLibrary::HoldsObjects(Entry->Type))
    {
        Add("Replace File\xE2\x80\xA6", EContentAction::Replace, bChanges,
            Explain("Picks a new version of its file; its settings and everything that uses it stay"));
    }
    if (Entry != nullptr && Entry->Type == FAssetsAssetTypes::DataTable && bOne)
    {
        Add("Turn into Files", EContentAction::SplitTable, bChanges, Explain("Makes each row a file of its own, in a folder with the name of the table; every reference keeps working."));
    }
    else if (LContentBrowserStepsLibrary::CanMakeTable(Data, Editor))
    {
        Add("Put into One Table", EContentAction::MakeTable, bChanges,
            Explain(bFolder ? "Makes one file of the data assets in the folder, with a row for each; every reference keeps working." : "Makes one file with a row for each of them; every reference keeps working."));
    }
    Items.Add(LMenusLibrary::Separator());
    Add("Copy Path", EContentAction::CopyPath, true, "Puts the path on the clipboard, such as Content/Meshes/Crate");
    Add("Show in File Manager", EContentAction::ShowInFileManager, true);
    if (Entry != nullptr && bOne)
    {
        Items.Add(LMenusLibrary::Command(Editor, "asset.references", FCommandArguments().SetArgument("asset", Entry->Id.ToString())));
        const FCommandArguments OnAsset = FCommandArguments().SetArgument("asset", Entry->Id.ToString());
        LMenusLibrary::AddExtensions(Items, Editor, FString::Format("{}.{}", FEditorMenus::ContentBrowserContext.GetText(), Entry->Type.GetText()), OnAsset);
        LMenusLibrary::AddExtensions(Items, Editor, FEditorMenus::ContentBrowserContext.GetText(), OnAsset);
    }
    Items.Add(LMenusLibrary::Separator());
    Add("Delete", EContentAction::Delete, bChanges, Explain("Goes to Saved/Deleted; asks first when references would break"));
    Items.Last().Tone = EUITone::Error;
    return Items;
}

void LContentBrowserLibrary::AddOpenItems(
    TArray<FMenuItem>& Items, MEditor& Editor, const FAssetEntry& Entry, bool bCanChange, FStringView WhyNot)
{
    const bool bCanEdit = !Editor.IsPlaying();
    const bool bEditedElsewhere = Entry.Type == FWorldAssetTypes::Scene || Entry.Type == FWorldAssetTypes::Prefab;
    const bool bCanOpen = !bEditedElsewhere || bCanChange;
    FMenuItem Open = LMenusLibrary::Action("Open", EContentAction::Open, false, bCanOpen, {},
        bCanOpen ? FString("A scene replaces the open one; other assets open in a tab.") : FString(WhyNot));
    Open.Shortcut = "Enter";
    Items.Add(MoveTemp(Open));
    if (Entry.Type == FWorldAssetTypes::Scene)
    {
        // A scene goes into the open scene as an instance, also while a prefab's tab shows; not into itself
        const bool bOpen = Entry.Id == Editor.GetSceneDocument().GetAssetId();
        Items.Add(LMenusLibrary::Action("Place in Scene", EContentAction::PlaceInScene, false, bCanEdit && !bOpen, {},
            bOpen ? "This scene is open: a scene cannot hold itself."
                  : "Places this scene as an instance: its entities under a new root, without its World Settings."));
    }
    else if (Entry.Type == FWorldAssetTypes::Prefab)
    {
        Items.Add(LMenusLibrary::Action("Place in Scene", EContentAction::PlaceInScene, false, bCanEdit, {}, "Places an instance of this prefab in the scene."));
    }
    else if (LAssetPlacementLibrary::CanPlace(Editor, Entry))
    {
        Items.Add(LMenusLibrary::Action("Place in Scene", EContentAction::PlaceInScene, false, bCanEdit, {},
            "Places it in the middle of the view"));
    }
}

TResult<FString> LContentBrowserLibrary::RunMenuItem(FContentBrowserData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
    {
        return LMenusLibrary::Run(Editor, Item);
    }
    const EContentAction Action = static_cast<EContentAction>(Item.Action);
    switch (Action)
    {
    case EContentAction::TilesSmall:
    case EContentAction::TilesMedium:
    case EContentAction::TilesLarge:
    case EContentAction::ToggleType:
    case EContentAction::ClearFilters:
        LContentBrowserStepsLibrary::RunViewAction(Data, Editor, Action, Item.Value);
        return FString();
    case EContentAction::NewAsset:
        return LContentBrowserStepsLibrary::MakeAsset(Data, Editor, Item.Value);
    default:
        return Run(Data, Editor, Action);
    }
}

TArray<FContentKeyView> LContentBrowserLibrary::GetKeys(MEditor& Editor)
{
    // The same keys as in the scene, also when the user changed them
    struct FPair
    {
        FStringView Command;
        EContentAction Action;
    };
    static constexpr FPair Pairs[] = {
        {"entity.delete", EContentAction::Delete},
        {"outliner.rename", EContentAction::Rename},
        {"entity.duplicate", EContentAction::Duplicate},
        {"entity.create", EContentAction::NewFolder},
        {"edit.copy", EContentAction::Copy},
        {"edit.cut", EContentAction::Cut},
        {"edit.paste", EContentAction::Paste},
        {"select.all", EContentAction::SelectAll},
        {"edit.undo", EContentAction::Undo},
        {"edit.redo", EContentAction::Redo},
    };
    TArray<FContentKeyView> Keys;
    for (const FPair& Pair : Pairs)
    {
        const FCommandDesc* const Command = Editor.GetCommands().FindCommand(Pair.Command);
        if (Command != nullptr && !Command->Shortcut.IsEmpty())
        {
            Keys.Add(FContentKeyView(Pair.Action, Command->Shortcut));
        }
    }
    return Keys;
}

TResult<FString> LContentBrowserLibrary::Run(FContentBrowserData& Data, MEditor& Editor, EContentAction Action)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    switch (Action)
    {
    case EContentAction::Open:
        if (!Data.SelectedFolder.IsEmpty())
        {
            ShowFolder(Data, FString(Data.SelectedFolder));
            return FString();
        }
        return Open(Editor, Data.Selected);
    case EContentAction::EditTogether:
        (void)Editor.RunCommand("asset.editTogether",
            FCommandArguments().SetArgument("asset", LContentBrowserStepsLibrary::GetSelectionText(Data)));
        return FString();
    case EContentAction::PlaceInScene:
        if (Entry != nullptr && (Entry->Type == FWorldAssetTypes::Scene || Entry->Type == FWorldAssetTypes::Prefab))
        {
            (void)Editor.RunCommandInScene("prefab.place", FCommandArguments().SetArgument("prefab", Entry->Id.ToString()));
        }
        else if (Entry != nullptr)
        {
            LAssetPlacementLibrary::Place(Editor, *Entry, Editor.GetViewCenter());
        }
        return FString();
    case EContentAction::ShowInFileManager:
        return LContentBrowserStepsLibrary::ShowInFileManager(Data, Editor);
    case EContentAction::Rename:
        return LContentBrowserStepsLibrary::StartRename(Data, Editor);
    case EContentAction::Move:
        Data.MoveTarget = Data.Folder;
        Data.bOpenMoveMenu = true;
        return FString();
    case EContentAction::Duplicate:
        return LContentBrowserStepsLibrary::Duplicate(Data, Editor,
            Data.SelectedFolder.IsEmpty() ? LContentBrowserStepsLibrary::GetSelectionText(Data) : FString(), {});
    case EContentAction::Copy:
    case EContentAction::Cut:
        LContentBrowserStepsLibrary::Copy(Data, Action == EContentAction::Cut);
        return FString();
    case EContentAction::Paste:
        return LContentBrowserStepsLibrary::Paste(Data, Editor);
    case EContentAction::CopyPath:
        LUILibrary::CopyToClipboard(Entry != nullptr ? Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetDisplayPath(*Entry) : Data.SelectedFolder);
        return FString();
    case EContentAction::Delete:
        return LContentBrowserStepsLibrary::Delete(Data, Editor);
    case EContentAction::MakeTable:
        return LContentBrowserStepsLibrary::MakeTable(Data, Editor);
    case EContentAction::SplitTable:
        return LContentBrowserStepsLibrary::SplitTable(Data, Editor);
    case EContentAction::NewFolder:
        return LContentBrowserStepsLibrary::MakeFolder(Data, Editor);
    case EContentAction::Import:
        Import(Data, Editor);
        return FString();
    case EContentAction::Replace:
        Import(Data, Editor, Data.Selected);
        return FString();
    case EContentAction::SelectAll:
        SelectAll(Data);
        return FString();
    case EContentAction::Undo:
    case EContentAction::Redo:
        return LContentBrowserStepsLibrary::Undo(Data, Editor, Action == EContentAction::Redo);
    default:
        return FString();
    }
}

void LContentBrowserLibrary::SelectAll(FContentBrowserData& Data)
{
    TArray<FAssetId> Assets;
    for (const FContentTileView& Tile : Data.Tiles)
    {
        if (Tile.Id.IsValid())
        {
            Assets.Add(Tile.Id);
        }
    }
    const FAssetId Last = Assets.IsEmpty() ? FAssetId() : Assets.Last();
    LContentBrowserStepsLibrary::SetSelection(Data, MoveTemp(Assets), Last);
}

FContentDetailsView LContentBrowserLibrary::GetDetails(FContentBrowserData& Data, MEditor& Editor)
{
    FContentDetailsView View;
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Entry = Registry.FindAsset(Data.Selected);
    const bool bFolder = !Data.SelectedFolder.IsEmpty();
    if (Entry == nullptr && !bFolder)
    {
        return View;
    }
    LContentBrowserStepsLibrary::RefreshReferences(Data, Editor);
    View.bHasSelection = true;
    View.bOneAsset = !bFolder && Data.SelectedAssets.Num() == 1;
    View.bSeveral = !bFolder && !View.bOneAsset;
    View.MoreLine = Data.InfoMore;
    View.MoreTooltip = Data.InfoWarnings;
    if (View.bOneAsset)
    {
        const FAssetTypeDesc* const Type = Registry.GetAssetTypes().FindDesc(Entry->Type);
        View.TypeTag = Registry.GetLabel(Entry->Type).ToUpper();
        View.Tone = Type != nullptr ? Type->Tone : EUITone::Muted;
        View.Name = MAssetRegistry::GetDisplayName(*Entry);
        View.Line = Data.Info;
        View.Path = Registry.GetDisplayPath(*Entry);
    }
    else
    {
        View.TypeTag = bFolder ? FString("FOLDER") : FString::Format("{} ASSETS", Data.SelectedAssets.Num());
        View.Name = bFolder ? LPathLibrary::GetFileName(Data.SelectedFolder) : FString();
        View.Line = Data.Info;
        View.Path = bFolder ? Data.SelectedFolder : FString();
    }
    if (const TResult<void> CanChange = LContentBrowserStepsLibrary::CheckCanChange(Data, Editor); CanChange.IsError())
    {
        View.KeptText = CanChange.GetError().Message;
    }

    // The delete's question: what will break
    View.bConfirmingDelete = Data.bConfirmingDelete;
    const int32 Broken = Data.Users.References.Num();
    const int32 Unread = Data.Users.Unread.Num();
    View.DeleteTitle = Broken > 0
        ? FString::Format("{} will break", FString::FormatCount(Broken, "reference", "references"))
        : FString::Format("{} cannot be read and may use it", FString::FormatCount(Unread, "file", "files"));
    View.DeleteText = Broken > 0
        ? "They keep pointing at what is gone and show up in Problems until you fix them. Undo brings it back."
        : "Fix the file first to be sure. Undo brings it back.";

    // What points at it, and what it points at
    View.ReferencesTitle = Broken > 0 ? FString::Format("Referenced by \xC2\xB7 {}", Broken) : FString("Referenced by");
    for (const FAssetReference& Reference : Data.Users.References)
    {
        FContentReferenceView Row;
        Row.Where = Reference.Where;
        Row.Field = Reference.Field;
        Row.Holder = Reference.Holder;
        View.References.Add(MoveTemp(Row));
    }
    for (const FUnreadAsset& File : Data.Users.Unread)
    {
        FContentReferenceView Row;
        Row.Where = File.Where;
        Row.Field = "cannot be read";
        Row.Holder = File.Holder;
        Row.Reason = File.Reason;
        View.References.Add(MoveTemp(Row));
    }
    for (const FAssetId Dependency : Data.Dependencies)
    {
        if (const FAssetEntry* const Used = Registry.FindAsset(Dependency))
        {
            FContentDependencyView Row;
            Row.Id = Dependency;
            Row.Name = MAssetRegistry::GetDisplayName(*Used);
            Row.Path = Registry.GetDisplayPath(*Used);
            View.Dependencies.Add(MoveTemp(Row));
        }
    }
    return View;
}

bool LContentBrowserLibrary::IsRenaming(const FContentBrowserData& Data, const FContentTileView& Tile)
{
    return Data.bRenaming && IsSelected(Data, Tile);
}

bool LContentBrowserLibrary::TakeRenameFocus(FContentBrowserData& Data)
{
    const bool bFocus = Data.bFocusRename;
    Data.bFocusRename = false;
    return bFocus;
}

FString LContentBrowserLibrary::GetNameToChange(const FContentBrowserData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    return Entry != nullptr ? MAssetRegistry::GetDisplayName(*Entry) : LPathLibrary::GetFileName(Data.SelectedFolder);
}

TResult<void> LContentBrowserLibrary::CheckName(const FContentBrowserData& Data, MEditor& Editor, FStringView Name)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FStringView Typed = Name.TrimStartAndEnd();
    if (const FAssetEntry* const Entry = Registry.FindAsset(Data.Selected))
    {
        return LAssetCommandsLibrary::CheckRename(*Entry, Typed, Registry);
    }
    ENGINE_RETURN_IF_ERROR(LAssetCommandsLibrary::CheckName(Typed, "a folder"));
    const FString Path = LPathLibrary::Combine(LPathLibrary::GetDirectory(Data.SelectedFolder), Typed);
    const bool bTaken = !Path.Equals(Data.SelectedFolder, ECaseSensitivity::Insensitive) && LContentBrowserStepsLibrary::HasFolder(Data, Path);
    return bTaken ? MakeError("There is already a folder named {}.", Typed) : TResult<void>();
}

TResult<FString> LContentBrowserLibrary::EndRename(FContentBrowserData& Data, MEditor& Editor, FStringView Name)
{
    Data.bRenaming = false;
    const FStringView Typed = Name.TrimStartAndEnd();
    if (Typed == GetNameToChange(Data, Editor))
    {
        return FString();
    }
    if (const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected))
    {
        const TResult<FCommandResult> Renamed = LContentBrowserStepsLibrary::RunCommand(Data, Editor, "asset.rename",
            FCommandArguments().SetArgument("asset", Entry->Id.ToString()).SetArgument("name", Typed));
        ENGINE_RETURN_IF_ERROR(Renamed);
        return Renamed->Message;
    }
    return LContentBrowserStepsLibrary::MoveFolder(
        Data, Editor, Data.SelectedFolder, LPathLibrary::Combine(LPathLibrary::GetDirectory(Data.SelectedFolder), Typed));
}
TArray<FContentMoveChoiceView> LContentBrowserLibrary::GetMoveChoices(const FContentBrowserData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    const FString Current = Entry != nullptr ? LContentBrowserStepsLibrary::GetFolderOf(Editor, *Entry) : LPathLibrary::GetDirectory(Data.SelectedFolder);
    TArray<FContentMoveChoiceView> Choices;
    for (const FContentFolderView& Folder : Data.Folders)
    {
        const bool bInItself = !Data.SelectedFolder.IsEmpty() && LContentBrowserStepsLibrary::IsInFolder(Folder.Path, Data.SelectedFolder);
        if (LContentBrowserStepsLibrary::IsInFolder(Folder.Path, LContentBrowserStepsLibrary::ProjectRoot) && !bInItself)
        {
            FContentMoveChoiceView Choice;
            Choice.Path = Folder.Path;
            Choice.bCurrent = Folder.Path == Current;
            Choices.Add(MoveTemp(Choice));
        }
    }
    return Choices;
}

TResult<FString> LContentBrowserLibrary::MoveTo(FContentBrowserData& Data, MEditor& Editor, FStringView Folder)
{
    const FString Selection = LContentBrowserStepsLibrary::GetSelectionText(Data);
    if (Selection.IsEmpty())
    {
        return FString();
    }
    return Data.SelectedFolder.IsEmpty() ? LContentBrowserStepsLibrary::MoveAssets(Data, Editor, Selection, Folder)
                                         : DropFolder(Data, Editor, Selection, Folder);
}

TResult<FString> LContentBrowserLibrary::DropAsset(
    FContentBrowserData& Data, MEditor& Editor, FStringView Payload, FStringView Folder)
{
    const TOptional<FAssetId> Id = FAssetId::Parse(Payload);
    const bool bSelected = Id.IsSet() && Data.SelectedSet.Contains(Id.GetValue());
    const FString Ids = bSelected ? LContentBrowserStepsLibrary::GetSelectionText(Data) : FString(Payload);
    return LContentBrowserStepsLibrary::MoveAssets(Data, Editor, Ids, Folder);
}

TResult<FString> LContentBrowserLibrary::DropFolder(
    FContentBrowserData& Data, MEditor& Editor, FStringView Payload, FStringView Folder)
{
    const FString Path = FString(Payload);
    if (Path == Folder || LPathLibrary::GetDirectory(Path) == Folder)
    {
        return FString();
    }
    return LContentBrowserStepsLibrary::MoveFolder(Data, Editor, Path, LPathLibrary::Combine(Folder, LPathLibrary::GetFileName(Path)));
}

TResult<FString> LContentBrowserLibrary::ConfirmDelete(FContentBrowserData& Data, MEditor& Editor)
{
    const bool bFolder = !Data.SelectedFolder.IsEmpty();
    const FCommandArguments Arguments = FCommandArguments()
        .SetArgument(bFolder ? "folder" : "asset", LContentBrowserStepsLibrary::GetSelectionText(Data))
        .SetArgument("force", "true");
    Data.bConfirmingDelete = false;
    const TResult<FCommandResult> Deleted =
        LContentBrowserStepsLibrary::RunCommand(Data, Editor, bFolder ? "folder.delete" : "asset.delete", Arguments);
    ENGINE_RETURN_IF_ERROR(Deleted);
    const FCommandDesc* const Undo = Editor.GetCommands().FindCommand("edit.undo");
    return FString::Format("{} {} in the Content Browser brings it back.", Deleted->Message,
        Undo != nullptr && !Undo->Shortcut.IsEmpty() ? Undo->Shortcut : FString("asset.undo"));
}

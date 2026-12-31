#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserStepsLibrary.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Libraries/LAssetTablesLibrary.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/Commands/Libraries/LAssetCommandsLibrary.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "Platform/Libraries/LPlatformShellLibrary.h"
#include "UI/Libraries/LUILibrary.h"

TResult<FCommandResult> LContentBrowserStepsLibrary::RunCommand(
    FContentBrowserData& Data, MEditor& Editor, FStringView Id, const FCommandArguments& Arguments)
{
    Data.ReferencesAt = UINT64_MAX;
    return Editor.GetCommands().Run(Id, Arguments, EChangeSource::Editor);
}

TResult<void> LContentBrowserStepsLibrary::CheckCanChange(const FContentBrowserData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    for (const FAssetId Id : Data.SelectedAssets)
    {
        if (const FAssetEntry* const Entry = Registry.FindAsset(Id))
        {
            ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
        }
    }
    if (!Data.SelectedFolder.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(LAssetCommandsLibrary::CheckFolder(Data.SelectedFolder, Registry));
    }
    return {};
}

TResult<FString> LContentBrowserStepsLibrary::StartRename(FContentBrowserData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    const FString Folder = Data.SelectedFolder;
    if ((Entry == nullptr && Folder.IsEmpty()) || Folder == ProjectRoot)
    {
        return FString();
    }
    ENGINE_RETURN_IF_ERROR(CheckCanChange(Data, Editor));

    // The name is typed in the tile, so the tile has to show
    const bool bShows = Data.Tiles.ContainsByPredicate([&Data](const FContentTileView& Tile)
    {
        return LContentBrowserLibrary::IsSelected(Data, Tile);
    });
    if (!bShows)
    {
        const FString Place = Entry != nullptr ? GetFolderOf(Editor, *Entry) : LPathLibrary::GetDirectory(Folder);
        LContentBrowserLibrary::ShowPlace(Data, FContentPlace(Place, FAssetId()));
        Refresh(Data, Editor);
    }

    // Of several, the one clicked last is renamed
    if (Entry != nullptr)
    {
        SetSelection(Data, {Entry->Id}, Entry->Id);
    }
    else
    {
        SetSelection(Data, {}, FAssetId(), Folder);
    }
    Data.bRenaming = true;
    Data.bFocusRename = true;
    Data.bRevealSelected = true;
    return FString();
}

TResult<FString> LContentBrowserStepsLibrary::Duplicate(
    FContentBrowserData& Data, MEditor& Editor, FStringView Ids, FStringView Folder)
{
    if (Ids.IsEmpty())
    {
        return FString();
    }
    FCommandArguments Arguments = FCommandArguments().SetArgument("asset", Ids);
    if (!Folder.IsEmpty())
    {
        Arguments.SetArgument("folder", Folder);
    }
    const TResult<FCommandResult> Copied = RunCommand(Data, Editor, "asset.duplicate", Arguments);
    ENGINE_RETURN_IF_ERROR(Copied);

    // The copy is the one to change next; a module's asset has its copy in the project
    LContentBrowserLibrary::BrowseTo(Data, Editor, FAssetId(Copied->Asset));
    return Copied->Message;
}

void LContentBrowserStepsLibrary::Copy(FContentBrowserData& Data, bool bCut)
{
    if (!Data.SelectedAssets.IsEmpty())
    {
        const FString Text = GetSelectionText(Data);
        LUILibrary::CopyToClipboard(Text);
        Data.CutText = bCut ? Text : FString();
    }
}

TResult<FString> LContentBrowserStepsLibrary::Paste(FContentBrowserData& Data, MEditor& Editor)
{
    const FString Text = LUILibrary::GetClipboard();
    bool bAssets = !Text.IsEmpty();
    for (const FString& Part : Text.Split(",", true))
    {
        const TOptional<FAssetId> Id = FAssetId::Parse(Part);
        bAssets = bAssets && Id.IsSet()
            && Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Id.GetValue()) != nullptr;
    }
    if (!bAssets)
    {
        return MakeError("The clipboard holds no assets: copy one here first.");
    }
    if (Text != Data.CutText)
    {
        return Duplicate(Data, Editor, Text, Data.Folder);
    }
    TResult<FString> Moved = MoveAssets(Data, Editor, Text, Data.Folder);
    if (Moved.IsOk())
    {
        Data.CutText.Clear();
    }
    return Moved;
}

TResult<FString> LContentBrowserStepsLibrary::Delete(FContentBrowserData& Data, MEditor& Editor)
{
    if (GetSelectionText(Data).IsEmpty())
    {
        return FString();
    }
    ENGINE_RETURN_IF_ERROR(CheckCanChange(Data, Editor));

    // Undo brings it back, so only a delete that breaks something asks
    Data.ReferencesAt = UINT64_MAX;
    RefreshReferences(Data, Editor);
    if (Data.Users.IsEmpty())
    {
        return LContentBrowserLibrary::ConfirmDelete(Data, Editor);
    }
    Data.bConfirmingDelete = true;
    Data.bRenaming = false;
    return FString();
}

bool LContentBrowserStepsLibrary::CanMakeTable(const FContentBrowserData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const auto Fits = [&Registry](const FAssetEntry* Entry)
    {
        const FAssetTypeDesc* const Type = Entry != nullptr ? Registry.GetAssetTypes().FindDesc(Entry->Type) : nullptr;
        return Type != nullptr && Type->bInTables;
    };
    if (Data.SelectedFolder.IsEmpty())
    {
        return !Data.SelectedAssets.IsEmpty() && !Data.SelectedAssets.ContainsByPredicate([&](FAssetId Id) { return !Fits(Registry.FindAsset(Id)); });
    }
    return Data.SelectedFolder != ProjectRoot && Registry.GetEntries().ContainsByPredicate([&](const FAssetEntry& Entry)
    {
        return Fits(&Entry) && GetFolderOf(Editor, Entry) == Data.SelectedFolder;
    });
}

TResult<FString> LContentBrowserStepsLibrary::MakeTable(FContentBrowserData& Data, MEditor& Editor)
{
    const bool bFolder = !Data.SelectedFolder.IsEmpty();
    const TResult<FCommandResult> Made = RunCommand(Data, Editor, "table.make",
        FCommandArguments().SetArgument(bFolder ? "folder" : "asset", bFolder ? Data.SelectedFolder : GetSelectionText(Data)));
    ENGINE_RETURN_IF_ERROR(Made);
    LContentBrowserLibrary::BrowseTo(Data, Editor, FAssetId(Made->Asset));

    // A folder gave the table its name; one of chosen files still needs one
    return bFolder ? TResult<FString>(Made->Message) : StartRename(Data, Editor);
}

TResult<FString> LContentBrowserStepsLibrary::SplitTable(FContentBrowserData& Data, MEditor& Editor)
{
    const TResult<FCommandResult> Made = RunCommand(Data, Editor, "table.split", FCommandArguments().SetArgument("asset", Data.Selected.ToString()));
    ENGINE_RETURN_IF_ERROR(Made);
    LContentBrowserLibrary::BrowseTo(Data, Editor, FAssetId(Made->Asset));
    return Made->Message;
}

TResult<FString> LContentBrowserStepsLibrary::MakeFolder(FContentBrowserData& Data, MEditor& Editor)
{
    FString Path = FString::Format("{}/New Folder", Data.Folder);
    for (int32 Number = 2; HasFolder(Data, Path); ++Number)
    {
        Path = FString::Format("{}/New Folder {}", Data.Folder, Number);
    }
    ENGINE_RETURN_IF_ERROR(RunCommand(Data, Editor, "folder.create", FCommandArguments().SetArgument("folder", Path)));
    LContentBrowserLibrary::ShowPlace(Data, FContentPlace(Data.Folder, FAssetId()));
    Refresh(Data, Editor);
    LContentBrowserLibrary::SelectFolder(Data, Path);
    return StartRename(Data, Editor);
}

TResult<FString> LContentBrowserStepsLibrary::MakeAsset(FContentBrowserData& Data, MEditor& Editor, FStringView Type)
{
    const FAssetTypeDesc* const Desc =
        Editor.GetApplication().GetSubsystem<MAssetRegistry>().GetAssetTypes().FindDesc(FName::FromRuntime(Type));
    const FString Name = FString::Format("New {}", Desc != nullptr ? Desc->GetLabel() : Type);
    const TResult<FCommandResult> Made = RunCommand(Data, Editor, "asset.create",
        FCommandArguments().SetArgument("name", Name).SetArgument("type", Type).SetArgument("folder", Data.Folder));
    ENGINE_RETURN_IF_ERROR(Made);
    LContentBrowserLibrary::BrowseTo(Data, Editor, FAssetId(Made->Asset));
    return StartRename(Data, Editor);
}

TResult<FString> LContentBrowserStepsLibrary::Undo(FContentBrowserData& Data, MEditor& Editor, bool bRedo)
{
    const TResult<FCommandResult> Done = RunCommand(Data, Editor, bRedo ? "asset.redo" : "asset.undo", {});
    ENGINE_RETURN_IF_ERROR(Done);
    LContentBrowserLibrary::BrowseTo(Data, Editor, FAssetId(Done->Asset));
    return Done->Message;
}

TResult<FString> LContentBrowserStepsLibrary::ShowInFileManager(const FContentBrowserData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    if (const FAssetEntry* const Entry = Registry.FindAsset(Data.Selected))
    {
        ENGINE_RETURN_IF_ERROR(LPlatformShellLibrary::OpenFile(LPathLibrary::GetDirectory(LAssetTablesLibrary::GetFile(Entry->File))));
        return FString();
    }

    // A folder's path starts with Content or the name of its module
    const FString Folder = Data.SelectedFolder.IsEmpty() ? Data.Folder : Data.SelectedFolder;
    const FString Root = Folder.Split("/", true)[0];
    FString Directory = Registry.GetContentDirectory();
    for (const FModuleContent& Content : Registry.GetModuleContent())
    {
        if (Content.Module == Root)
        {
            Directory = Content.Directory;
        }
    }
    if (Folder != Root)
    {
        Directory = LPathLibrary::Combine(Directory, Folder.Mid(Root.Len() + 1));
    }
    ENGINE_RETURN_IF_ERROR(LPlatformShellLibrary::OpenFile(Directory));
    return FString();
}

TResult<FString> LContentBrowserStepsLibrary::MoveFolder(
    FContentBrowserData& Data, MEditor& Editor, const FString& Path, const FString& To)
{
    const TResult<FCommandResult> Moved =
        RunCommand(Data, Editor, "folder.move", FCommandArguments().SetArgument("folder", Path).SetArgument("to", To));
    ENGINE_RETURN_IF_ERROR(Moved);

    // The shown and the selected folder go along
    for (FString* const Shown : {&Data.Folder, &Data.SelectedFolder})
    {
        if (IsInFolder(*Shown, Path))
        {
            *Shown = FString::Format("{}{}", To, Shown->Mid(Path.Len()));
        }
    }
    return Moved->Message;
}

TResult<FString> LContentBrowserStepsLibrary::MoveAssets(
    FContentBrowserData& Data, MEditor& Editor, FStringView Ids, FStringView Folder)
{
    const TResult<FCommandResult> Moved = RunCommand(
        Data, Editor, "asset.move", FCommandArguments().SetArgument("asset", Ids).SetArgument("folder", Folder));
    ENGINE_RETURN_IF_ERROR(Moved);
    return Moved->Message;
}

#include "ContentBrowserPanel/Library/FContentBrowserSteps.h"

#include "Application/MApplication.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/MCommands.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Platform/Library/FPlatformShell.h"
#include "UI/MUIContext.h"
#include "UI/Widgets/SUI.h"

TResult<FCommandResult> FContentBrowserSteps::RunCommand(
    FContentBrowserData& Data, MEditor& Editor, FStringView Id, const MCommandArguments& Arguments)
{
    Data.ReferencesAt = UINT64_MAX;
    return Editor.GetCommands().Run(Id, Arguments, EChangeSource::Editor);
}

TResult<FString> FContentBrowserSteps::ImportFiles(
    FContentBrowserData& Data, MEditor& Editor, const TArray<FString>& Files, FAssetId Replacing)
{
    MCommandArguments Arguments;
    Arguments.SetArgument("file", FString::Join(Files, "|"));
    Arguments.SetArgument("replace", "true");
    if (Replacing.IsValid())
    {
        Arguments.SetArgument("asset", Replacing.ToString());
    }
    if (IsInFolder(Data.Folder, ProjectRoot))
    {
        Arguments.SetArgument("folder", Data.Folder);
    }
    const TResult<FCommandResult> Imported = RunCommand(Data, Editor, "asset.import", Arguments);
    ENGINE_RETURN_IF_ERROR(Imported);
    const FAssetId Id = FAssetId(Imported->Asset);
    FContentBrowser::BrowseTo(Data, Editor, Id);

    // One new model or picture has settings to check; anything else can be taken back
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Id);
    const bool bSettings = Files.Num() == 1 && Imported->Message.StartsWith("Imported") && Entry != nullptr
        && (Entry->Type == FAssetsAssetTypes::Mesh || Entry->Type == FAssetsAssetTypes::Texture);
    FUINotifyAction Action;
    Action.Label = bSettings ? "Import Settings" : "Undo";
    Action.Run = [&Editor, Id, bSettings]()
    {
        (void)(bSettings ? Editor.RunCommand("asset.view", MCommandArguments().SetArgument("asset", Id.ToString()))
                         : Editor.RunCommand("asset.undo"));
    };
    Editor.GetApplication().GetUI().Notify(EUINotify::Success, Imported->Message, MoveTemp(Action));
    return FString();
}

TResult<void> FContentBrowserSteps::CheckCanChange(const FContentBrowserData& Data, MEditor& Editor)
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
        ENGINE_RETURN_IF_ERROR(FAssetCommands::CheckFolder(Data.SelectedFolder, Registry));
    }
    return {};
}

TResult<FString> FContentBrowserSteps::StartRename(FContentBrowserData& Data, MEditor& Editor)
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
        return FContentBrowser::IsSelected(Data, Tile);
    });
    if (!bShows)
    {
        const FString Place = Entry != nullptr ? GetFolderOf(Editor, *Entry) : FPath::GetDirectory(Folder);
        FContentBrowser::ShowPlace(Data, FContentPlace(Place, FAssetId()));
        Refresh(Data, Editor);
    }

    // Of several, the one clicked last is renamed
    if (Entry != nullptr)
    {
        SetSelection(Data, {Entry->Id}, Entry->Id);
        Data.Draft = MAssetRegistry::GetDisplayName(*Entry);
    }
    else
    {
        SetSelection(Data, {}, FAssetId(), Folder);
        Data.Draft = FPath::GetFileName(Folder);
    }
    Data.bRenaming = true;
    Data.bFocusRename = true;
    Data.bRevealSelected = true;
    return FString();
}

TResult<FString> FContentBrowserSteps::Duplicate(
    FContentBrowserData& Data, MEditor& Editor, FStringView Ids, FStringView Folder)
{
    if (Ids.IsEmpty())
    {
        return FString();
    }
    MCommandArguments Arguments = MCommandArguments().SetArgument("asset", Ids);
    if (!Folder.IsEmpty())
    {
        Arguments.SetArgument("folder", Folder);
    }
    const TResult<FCommandResult> Copied = RunCommand(Data, Editor, "asset.duplicate", Arguments);
    ENGINE_RETURN_IF_ERROR(Copied);

    // The copy is the one to change next; a module's asset has its copy in the project, so that folder shows
    FContentBrowser::BrowseTo(Data, Editor, FAssetId(Copied->Asset));
    return Copied->Message;
}

void FContentBrowserSteps::Copy(FContentBrowserData& Data, bool bCut)
{
    if (!Data.SelectedAssets.IsEmpty())
    {
        const FString Text = GetSelectionText(Data);
        SUI::CopyToClipboard(Text);
        Data.CutText = bCut ? Text : FString();
    }
}

TResult<FString> FContentBrowserSteps::Paste(FContentBrowserData& Data, MEditor& Editor)
{
    const FString Text = SUI::GetClipboard();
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

TResult<FString> FContentBrowserSteps::Delete(FContentBrowserData& Data, MEditor& Editor)
{
    if (GetSelectionText(Data).IsEmpty())
    {
        return FString();
    }
    ENGINE_RETURN_IF_ERROR(CheckCanChange(Data, Editor));

    // Undo brings it back, so only a delete that breaks something asks
    RefreshReferences(Data, Editor);
    if (Data.References.IsEmpty())
    {
        return FContentBrowser::ConfirmDelete(Data, Editor);
    }
    Data.bConfirmingDelete = true;
    Data.bRenaming = false;
    return FString();
}

TResult<FString> FContentBrowserSteps::MakeFolder(FContentBrowserData& Data, MEditor& Editor)
{
    FString Path = FString::Format("{}/New Folder", Data.Folder);
    for (int32 Number = 2; HasFolder(Data, Path); ++Number)
    {
        Path = FString::Format("{}/New Folder {}", Data.Folder, Number);
    }
    ENGINE_RETURN_IF_ERROR(RunCommand(Data, Editor, "folder.create", MCommandArguments().SetArgument("folder", Path)));
    FContentBrowser::ShowPlace(Data, FContentPlace(Data.Folder, FAssetId()));
    Refresh(Data, Editor);
    FContentBrowser::SelectFolder(Data, Path);
    return StartRename(Data, Editor);
}

TResult<FString> FContentBrowserSteps::Undo(FContentBrowserData& Data, MEditor& Editor, bool bRedo)
{
    const TResult<FCommandResult> Done = RunCommand(Data, Editor, bRedo ? "asset.redo" : "asset.undo", {});
    ENGINE_RETURN_IF_ERROR(Done);
    FContentBrowser::BrowseTo(Data, Editor, FAssetId(Done->Asset));
    return Done->Message;
}

TResult<FString> FContentBrowserSteps::ShowInFileManager(const FContentBrowserData& Data, MEditor& Editor)
{
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    if (const FAssetEntry* const Entry = Registry.FindAsset(Data.Selected))
    {
        const FString Directory = FPath::GetDirectory(Entry->SourcePath);
        ENGINE_RETURN_IF_ERROR(
            FPlatformShell::OpenFile(Registry.IsFolderAsset(Entry->Type) ? FPath::GetDirectory(Directory) : Directory));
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
        Directory = FPath::Combine(Directory, Folder.Mid(Root.Len() + 1));
    }
    ENGINE_RETURN_IF_ERROR(FPlatformShell::OpenFile(Directory));
    return FString();
}

TResult<FString> FContentBrowserSteps::MoveFolder(
    FContentBrowserData& Data, MEditor& Editor, const FString& Path, const FString& To)
{
    const TResult<FCommandResult> Moved =
        RunCommand(Data, Editor, "folder.move", MCommandArguments().SetArgument("folder", Path).SetArgument("to", To));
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

TResult<FString> FContentBrowserSteps::MoveAssets(
    FContentBrowserData& Data, MEditor& Editor, FStringView Ids, FStringView Folder)
{
    const TResult<FCommandResult> Moved = RunCommand(
        Data, Editor, "asset.move", MCommandArguments().SetArgument("asset", Ids).SetArgument("folder", Folder));
    ENGINE_RETURN_IF_ERROR(Moved);
    return Moved->Message;
}

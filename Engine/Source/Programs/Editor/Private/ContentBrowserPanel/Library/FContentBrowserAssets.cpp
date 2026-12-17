#include "ContentBrowserPanel/Library/FContentBrowser.h"

#include "Application/MApplication.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommands.h"
#include "ContentBrowserPanel/Library/FContentBrowserSteps.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Menus/FEditorMenus.h"
#include "SceneEditing/MSceneDocument.h"
#include "World/FWorldAssetTypes.h"

TResult<FString> FContentBrowser::Open(MEditor& Editor, FAssetId Id)
{
    // Every type opens the same way; placing is a drag or Place in Scene
    const FAssetEntry* const Found = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Id);
    return Found != nullptr ? FContentBrowserSteps::OpenAsset(Editor, *Found) : TResult<FString>(FString());
}

TArray<FMenuItem> FContentBrowser::BuildAssetMenu(const FContentBrowserData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    if (Entry == nullptr)
    {
        return Items;
    }

    // Opening, editing, finding, and the delete last
    const bool bCanEdit = !Editor.IsPlaying();
    const TResult<void> CanChange = MAssetRegistry::CheckCanChange(*Entry);
    const bool bEditedElsewhere = Entry->Type == FWorldAssetTypes::Scene || Entry->Type == FWorldAssetTypes::Prefab;
    const bool bCanOpen = !bEditedElsewhere || (bCanEdit && CanChange.IsOk());
    const auto Explain = [&CanChange](FStringView Text)
    {
        return CanChange.IsError() ? CanChange.GetError().Message : FString(Text);
    };
    FMenuItem Open = FMenus::Action("Open", EContentAction::Open, false, bCanOpen, {},
        bCanOpen ? FString("command: asset.open") : Explain("Stop playing to open it."));
    Open.Shortcut = "Enter";
    Items.Add(MoveTemp(Open));
    if (Entry->Type == FWorldAssetTypes::Scene)
    {
        // A scene goes into another as an instance; not into itself
        const bool bOpen = FPath::Normalize(Entry->SourcePath) == FPath::Normalize(Editor.GetActiveFile().GetSceneFile());
        Items.Add(FMenus::Action("Place in Scene", EContentAction::PlaceInScene, false, bCanEdit && !bOpen, {},
            bOpen ? "This scene is open: a scene cannot hold itself."
                  : "Places this scene as an instance: its entities under a new root, without its World Settings. "
                    "command: prefab.place"));
    }
    else if (Entry->Type == FWorldAssetTypes::Prefab)
    {
        Items.Add(FMenus::Action("Place in Scene", EContentAction::PlaceInScene, false, bCanEdit, {}, "command: prefab.place"));
    }
    else if (Entry->Type == FAssetsAssetTypes::Mesh || Entry->Type == FAssetsAssetTypes::Texture || Entry->Type == FWorldAssetTypes::Flipbook)
    {
        Items.Add(FMenus::Action("Place in Scene", EContentAction::PlaceInScene, false, bCanEdit, {},
            "Places it in the middle of the view"));
    }

    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Action("Show in File Manager", EContentAction::ShowInFileManager));
    Items.Add(FMenus::Action("Rename", EContentAction::Rename, false, bCanEdit && CanChange.IsOk(), {}, Explain("command: asset.rename")));
    Items.Add(FMenus::Action("Duplicate", EContentAction::Duplicate, false, bCanEdit, {}, "command: asset.duplicate"));

    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Action("Show References", EContentAction::ShowReferences, false, true, {},
        "The details beside the tiles list what points at the asset"));
    FMenus::AddExtensions(Items, Editor, FEditorMenus::ContentBrowserContext.GetText(), MCommandArguments().SetArgument("asset", Entry->Id.ToString()));

    Items.Add(FMenus::Separator());
    FMenuItem Delete = FMenus::Action("Delete", EContentAction::Delete, false, bCanEdit && CanChange.IsOk(), {},
        Explain("command: asset.delete; asks first when references would break"));
    Delete.Tone = EUITone::Error;
    Items.Add(MoveTemp(Delete));
    return Items;
}

TResult<FString> FContentBrowser::RunMenuItem(FContentBrowserData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Type != EMenuItemType::Action)
    {
        return FMenus::Run(Editor, Item);
    }
    const EContentAction Action = static_cast<EContentAction>(Item.Action);
    switch (Action)
    {
    case EContentAction::Open:
    case EContentAction::PlaceInScene:
    case EContentAction::ShowInFileManager:
    case EContentAction::Rename:
    case EContentAction::Duplicate:
    case EContentAction::ShowReferences:
    case EContentAction::Delete:
        return FContentBrowserSteps::RunAssetAction(Data, Editor, Action);
    case EContentAction::TilesSmall:
    case EContentAction::TilesMedium:
    case EContentAction::TilesLarge:
    case EContentAction::ToggleType:
    case EContentAction::ClearFilters:
        FContentBrowserSteps::RunViewAction(Data, Editor, Action, Item.Value);
        break;
    }
    return FString();
}

TArray<FContentKeyView> FContentBrowser::GetKeys(MEditor& Editor)
{
    // The same keys as for entities, also when the user changed them
    struct FPair
    {
        FStringView Command;
        EContentAction Action;
    };
    static constexpr FPair Pairs[] = {
        {"entity.delete", EContentAction::Delete},
        {"entity.rename", EContentAction::Rename},
        {"entity.duplicate", EContentAction::Duplicate},
    };
    TArray<FContentKeyView> Keys;
    for (const FPair& Pair : Pairs)
    {
        const FCommandDesc* const Command = Editor.GetCommands().FindCommand(Pair.Command);
        if (Command != nullptr && !Command->Shortcut.IsEmpty())
        {
            FContentKeyView Key;
            Key.Action = Pair.Action;
            Key.Keys = Command->Shortcut;
            Keys.Add(MoveTemp(Key));
        }
    }
    return Keys;
}

TResult<FString> FContentBrowser::RunKey(FContentBrowserData& Data, MEditor& Editor, EContentAction Action)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    if (Entry == nullptr)
    {
        return FString();
    }
    if (Editor.IsPlaying())
    {
        return MakeError("Stop playing to change {}.", MAssetRegistry::GetDisplayName(*Entry));
    }
    if (Action != EContentAction::Duplicate)
    {
        ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
    }
    return FContentBrowserSteps::RunAssetAction(Data, Editor, Action);
}

FContentDetailsView FContentBrowser::GetDetails(FContentBrowserData& Data, MEditor& Editor)
{
    FContentDetailsView View;
    const MAssetRegistry& Registry = Editor.GetApplication().GetSubsystem<MAssetRegistry>();
    const FAssetEntry* const Found = Registry.FindAsset(Data.Selected);
    if (Found == nullptr)
    {
        return View;
    }
    const FAssetEntry Entry = *Found;
    FContentBrowserSteps::RefreshReferences(Data, Editor);

    // The type, the name, a line about it and where it is
    const FAssetTypeDesc* const Type = Registry.GetAssetTypes().FindDesc(Entry.Type);
    const FString TypeName = Registry.GetLabel(Entry.Type);
    View.bHasAsset = true;
    View.TypeTag = TypeName.ToUpper();
    View.Tone = Type != nullptr ? Type->Tone : EUITone::Muted;
    View.Name = MAssetRegistry::GetDisplayName(Entry);
    View.Line = FString::Format("{} \xC2\xB7 {}", TypeName, Data.Info);
    View.MoreLine = Data.InfoMore;
    View.MoreTooltip = Data.InfoWarnings;
    View.Path = Registry.GetDisplayPath(Entry);
    View.Note = Data.Note;
    View.bNoteFailed = Data.bNoteFailed;
    View.bCanEdit = !Editor.IsPlaying();
    if (const TResult<void> CanChange = MAssetRegistry::CheckCanChange(Entry); CanChange.IsError())
    {
        View.KeptText = CanChange.GetError().Message;
    }
    View.bRenaming = Data.bRenaming;
    View.Draft = Data.Draft;

    // The delete's question: what will break
    View.bConfirmingDelete = Data.bConfirmingDelete;
    View.bDeleteBreaks = !Data.References.IsEmpty();
    View.DeleteTitle = View.bDeleteBreaks
        ? FString::Format("{} will break", FString::FormatCount(Data.References.Num(), "reference", "references"))
        : FString::Format("Delete {}?", MAssetRegistry::GetDisplayName(Entry));
    View.DeleteText = View.bDeleteBreaks
        ? FString("They keep pointing at this id and show up in Problems until you fix them. The files go to the "
                  "project's Saved/Deleted folder, from where they can be put back.")
        : FString("Nothing uses it. Its files go to the project's Saved/Deleted folder.");
    View.DeleteButton = View.bDeleteBreaks ? FString("Delete Anyway") : FString("Delete");

    // What points at it, and what it points at
    View.ReferencesTitle = FString::Format("Referenced by \xC2\xB7 {}", Data.References.Num());
    for (const FAssetReference& Reference : Data.References)
    {
        FContentReferenceView Row;
        Row.Where = Reference.Where;
        Row.Field = Reference.Field;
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

void FContentBrowser::StartRename(FContentBrowserData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    if (Entry == nullptr)
    {
        return;
    }
    Data.bRenaming = true;
    Data.bConfirmingDelete = false;
    Data.Draft = MAssetRegistry::GetDisplayName(*Entry);
}

void FContentBrowser::SetDraft(FContentBrowserData& Data, FStringView Text)
{
    Data.Draft = FString(Text);
    Data.Note.Clear();
}

void FContentBrowser::ConfirmRename(FContentBrowserData& Data, MEditor& Editor)
{
    FContentBrowserSteps::RunOnSelected(Data, Editor, "asset.rename", MCommandArguments().SetArgument("name", Data.Draft));
    Data.bRenaming = Data.bNoteFailed;
}

void FContentBrowser::Duplicate(FContentBrowserData& Data, MEditor& Editor)
{
    const FAssetId Copy = FContentBrowserSteps::RunOnSelected(Data, Editor, "asset.duplicate", {});
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Copy);
    if (Entry == nullptr)
    {
        return;
    }

    // The copy is the one to change next; a module's asset has its copy in the project, so that folder shows
    const FString Note = Data.Note;
    const FString Folder = FContentBrowserSteps::GetFolderOf(Editor, *Entry);
    ShowPlace(Data, FContentPlace(FContentBrowserSteps::IsInFolder(Folder, Data.Folder) ? Data.Folder : Folder, Copy));
    Data.Note = Note;
}

void FContentBrowser::StartMove(FContentBrowserData& Data, MEditor& Editor)
{
    if (const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected))
    {
        Data.MoveTarget = FContentBrowserSteps::GetFolderOf(Editor, *Entry);
    }
}

TArray<FContentMoveChoiceView> FContentBrowser::GetMoveChoices(const FContentBrowserData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    const FString Current = Entry != nullptr ? FContentBrowserSteps::GetFolderOf(Editor, *Entry) : FString();
    TArray<FContentMoveChoiceView> Choices;
    for (const FContentFolderView& Folder : FContentBrowserSteps::GatherFolders(Editor))
    {
        if (FContentBrowserSteps::IsInFolder(Folder.Path, FContentBrowserSteps::ProjectRoot))
        {
            FContentMoveChoiceView Choice;
            Choice.Path = Folder.Path;
            Choice.bCurrent = Folder.Path == Current;
            Choices.Add(MoveTemp(Choice));
        }
    }
    return Choices;
}

void FContentBrowser::MoveTo(FContentBrowserData& Data, MEditor& Editor, FStringView Folder)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().FindAsset(Data.Selected);
    if (Entry != nullptr && Folder != FContentBrowserSteps::GetFolderOf(Editor, *Entry))
    {
        FContentBrowserSteps::RunOnSelected(Data, Editor, "asset.move", MCommandArguments().SetArgument("folder", Folder));
    }
}

void FContentBrowser::AskDelete(FContentBrowserData& Data)
{
    Data.bConfirmingDelete = true;
    Data.bRenaming = false;
}

void FContentBrowser::ConfirmDelete(FContentBrowserData& Data, MEditor& Editor)
{
    FContentBrowserSteps::RunOnSelected(Data, Editor, "asset.delete", MCommandArguments().SetArgument("force", "true"));
    Data.bConfirmingDelete = false;
}

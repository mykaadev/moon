#include "ContentBrowserPanel/Library/FContentBrowser.h"

#include "Application/MApplication.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommands.h"
#include "Common/Library/FAssetPlacement.h"
#include "Common/Library/FAssetThumbnails.h"
#include "ContentBrowserPanel/Library/FContentBrowserSteps.h"
#include "FileSystem/Library/FPath.h"
#include "MEditor.h"
#include "Meshes/Library/FMeshes.h"
#include "SceneEditing/MSceneDocument.h"
#include "UI/Widgets/SUI.h"

TArray<FString> FContentBrowser::DescribeMesh(const FMeshData& Mesh)
{
    // The full mesh: its triangles and draws, the images its materials show, and its nodes; and each level's triangles
    int32 Draws = 0;
    TArray<int32> LodTriangles;
    LodTriangles.Add(0);
    for (const FMeshSection& Section : Mesh.Sections)
    {
        while (LodTriangles.Num() <= Section.Lod)
        {
            LodTriangles.Add(0);
        }
        LodTriangles[Section.Lod] += static_cast<int32>(Section.IndexCount / 3);
        Draws += Section.Lod == 0 ? 1 : 0;
    }
    const int32 Triangles = LodTriangles[0];
    TArray<int32> Images;
    for (const FMeshMaterial& Material : Mesh.Materials)
    {
        for (const int32 Image : {Material.BaseColorImage, Material.MetalRoughImage, Material.NormalImage, Material.OcclusionImage, Material.EmissiveImage})
        {
            if (Image >= 0)
            {
                Images.AddUnique(Image);
            }
        }
    }
    int32 Sockets = 0;
    for (const FMeshNode& Node : Mesh.Nodes)
    {
        Sockets += Node.bSocket ? 1 : 0;
    }
    const FString Counts = FString::Format("{} {} \xC2\xB7 {} {} \xC2\xB7 {} {} \xC2\xB7 {} {} \xC2\xB7 {} {}", FContentBrowserSteps::GroupDigits(Triangles), Triangles == 1 ? "triangle" : "triangles",
        Draws, Draws == 1 ? "draw" : "draws", Images.Num(), Images.Num() == 1 ? "image" : "images", Mesh.Nodes.Num(), Mesh.Nodes.Num() == 1 ? "node" : "nodes",
        Sockets, Sockets == 1 ? "socket" : "sockets");

    // Then how a body collides on it, and only what it has of simpler levels and warnings
    TArray<FString> More;
    More.Add(Mesh.Collision.IsEmpty() ? FString("collides on its triangles, or a hull when moving")
                                      : FString::Format("{} collision {}", Mesh.Collision.Num(), Mesh.Collision.Num() == 1 ? "shape" : "shapes"));
    if (LodTriangles.Num() > 1)
    {
        TArray<FString> Levels;
        for (const int32 Count : LodTriangles)
        {
            Levels.Add(FContentBrowserSteps::GroupDigits(Count));
        }
        More.Add(FString::Format("{} LODs: {} triangles", LodTriangles.Num(), FString::Join(Levels, " / ")));
    }
    if (!Mesh.Parts.IsEmpty())
    {
        // Parts draw only on entities whose mesh component names them, so the list says which they are
        const TArray<FString> Names = FMeshes::GetPartNames(Mesh);
        More.Add(FString::Format("{} {} ({}), drawn only by entities that name them", Names.Num(), Names.Num() == 1 ? "part" : "parts", FString::Join(Names, ", ")));
    }
    if (!Mesh.Warnings.IsEmpty())
    {
        More.Add(FString::Format("{} {}", Mesh.Warnings.Num(), Mesh.Warnings.Num() == 1 ? "warning" : "warnings"));
    }
    return {Counts, FString::Join(More, " \xC2\xB7 ")};
}

FRunResult FContentBrowser::Open(FContentBrowserData& Data, MEditor& Editor, FAssetId Id)
{
    const FAssetEntry* const Found = Editor.GetApplication().GetAssetRegistry().Find(Id);
    if (Found == nullptr)
    {
        return {};
    }
    const FAssetEntry Entry = *Found;
    if (Entry.Type == EAssetType::Mesh)
    {
        return FContentBrowserSteps::ViewAsset(Editor, Entry);
    }
    if (Entry.Type == EAssetType::Texture || Entry.Type == EAssetType::Flipbook)
    {
        FAssetPlacement::Place(Editor, Entry, Editor.GetViewCenter());
    }
    else if (Entry.Type == EAssetType::Prefab && !Editor.IsPlaying())
    {
        FContentBrowserSteps::EditPrefab(Editor, Entry);
    }
    else if (Entry.Type == EAssetType::Sound)
    {
        return FContentBrowserSteps::PlaySound(Data, Editor, Entry);
    }
    else if (Entry.Type == EAssetType::Scene && !Editor.IsPlaying())
    {
        FContentBrowserSteps::OpenScene(Editor, Entry);
    }
    return {};
}

TArray<FMenuItem> FContentBrowser::BuildAssetMenu(const FContentBrowserData& Data, MEditor& Editor)
{
    TArray<FMenuItem> Items;
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssetRegistry().Find(Data.Selected);
    if (Entry == nullptr)
    {
        return Items;
    }

    // What the menu is about, then opening, editing, creating, finding, and the delete last
    const bool bCanEdit = !Editor.IsPlaying();
    Items.Add(FMenus::Header(FString::Format("{} \xC2\xB7 {}", FPath::GetFileName(Entry->SourcePath), FAssetThumbnails::GetTypeName(Entry->Type))));
    if (Entry->Type == EAssetType::Scene)
    {
        Items.Add(FMenus::Action("Open Scene", EContentAction::OpenScene, false, bCanEdit));

        // A scene goes into another as an instance; not into itself
        const bool bOpen = FPath::Normalize(Entry->SourcePath) == FPath::Normalize(Editor.GetActiveFile().GetSceneFile());
        Items.Add(FMenus::Action("Place in Scene", EContentAction::PlaceInScene, false, bCanEdit && !bOpen, {}, bOpen ? "This scene is open: a scene cannot hold itself." : "Places this scene as an instance: its entities under a new root, without its World Settings. command: prefab.place"));
    }
    else if (Entry->Type == EAssetType::Mesh)
    {
        Items.Add(FMenus::Action("View Mesh", EContentAction::ViewAsset, false, true, {}, "Opens the mesh in the Asset Viewer, on its own, with its collision and sockets. command: asset.view"));
        Items.Add(FMenus::Action("Place in Scene", EContentAction::PlaceInScene, false, bCanEdit, {}, "Places the mesh in the middle of the view"));
        Items.Add(FMenus::Action("Open in Default App", EContentAction::OpenInApp));
    }
    else if (Entry->Type == EAssetType::Sound)
    {
        Items.Add(FMenus::Action("Play Sound", EContentAction::PlaySound, false, true, {}, "Plays the sound once, to hear it"));
    }
    else if (Entry->Type == EAssetType::Prefab)
    {
        Items.Add(FMenus::Action("Edit Prefab", EContentAction::EditPrefab, false, bCanEdit, {}, "Opens the prefab in a tab of its own. command: prefab.edit"));
        Items.Add(FMenus::Action("Place in Scene", EContentAction::PlaceInScene, false, bCanEdit, {}, "command: prefab.place"));
    }
    else
    {
        Items.Add(FMenus::Action("Open in Default App", EContentAction::OpenInApp));
    }
    Items.Add(FMenus::Action("Show in Folder", EContentAction::ShowInFolder));
    Items.Add(FMenus::Action("Rename", EContentAction::Rename, false, bCanEdit, {}, "command: asset.rename"));
    Items.Add(FMenus::Action("Duplicate", EContentAction::Duplicate, false, bCanEdit, {}, "command: asset.duplicate"));

    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Unavailable("Reimport", "Assets load fresh from their files when the editor starts; reimport with import settings is not built yet"));
    Items.Add(FMenus::Unavailable("Reimport with New File\xE2\x80\xA6", "Reimport with import settings is not built yet"));
    Items.Add(FMenus::SubmenuBegin("Create"));
    Items.Add(FMenus::Unavailable("Sprite Sheet from This", "Sprite sheets are not built yet"));
    Items.Add(FMenus::Unavailable("Tileset from This", "Tilemaps are not built yet"));
    Items.Add(FMenus::Unavailable("Material Using This", "Materials are not built yet"));
    Items.Add(FMenus::SubmenuEnd());

    Items.Add(FMenus::Separator());
    Items.Add(FMenus::Action("Show References", EContentAction::ShowReferences, false, true, {}, "The details beside the tiles list what points at the asset"));
    Items.Add(FMenus::Action("Copy GUID", EContentAction::CopyId));

    Items.Add(FMenus::Separator());
    FMenuItem Delete = FMenus::Action("Delete", EContentAction::Delete, false, bCanEdit, {}, "command: asset.delete; asks first when references would break");
    Delete.Tone = EUITone::Error;
    Items.Add(MoveTemp(Delete));
    return Items;
}

FRunResult FContentBrowser::RunMenuItem(FContentBrowserData& Data, MEditor& Editor, const FMenuItem& Item)
{
    if (Item.Kind != EMenuItemKind::Action)
    {
        return FMenus::Run(Editor, Item);
    }
    const EContentAction Action = static_cast<EContentAction>(Item.Action);
    switch (Action)
    {
    case EContentAction::OpenScene:
    case EContentAction::EditPrefab:
    case EContentAction::PlaceInScene:
    case EContentAction::PlaySound:
    case EContentAction::ViewAsset:
    case EContentAction::OpenInApp:
    case EContentAction::ShowInFolder:
    case EContentAction::Rename:
    case EContentAction::Duplicate:
    case EContentAction::ShowReferences:
    case EContentAction::CopyId:
    case EContentAction::Delete:
        return FContentBrowserSteps::RunAssetAction(Data, Editor, Action);
    case EContentAction::RowsCompact:
    case EContentAction::RowsComfortable:
    case EContentAction::TilesSmall:
    case EContentAction::TilesMedium:
    case EContentAction::TilesLarge:
    case EContentAction::ToggleFilters:
    case EContentAction::ToggleFilterChip:
    case EContentAction::ClearFilters:
        FContentBrowserSteps::RunViewAction(Data, Editor, Action, Item.Value);
        break;
    }
    return {};
}

FContentDetailsView FContentBrowser::GetDetails(FContentBrowserData& Data, MEditor& Editor)
{
    FContentDetailsView View;
    const MAssetRegistry& Registry = Editor.GetApplication().GetAssetRegistry();
    const FAssetEntry* const Found = Registry.Find(Data.Selected);
    if (Found == nullptr)
    {
        return View;
    }
    const FAssetEntry Entry = *Found;
    FContentBrowserSteps::RefreshReferences(Data, Editor);

    // The kind, the name, a line about it, where it is, its id and the file that keeps the id
    const FStringView TypeName = FAssetThumbnails::GetTypeName(Entry.Type);
    View.bHasAsset = true;
    View.TypeTag = FString(TypeName).ToUpper();
    View.Tone = FContentBrowserSteps::GetTone(Entry.Type);
    View.Name = FPath::GetBaseFileName(Entry.SourcePath);
    View.Line = FString::Format("{} \xC2\xB7 {}", TypeName, Data.Info);
    View.MoreLine = Data.InfoMore;
    View.MoreTooltip = Data.InfoWarnings;
    View.Path = FAssetCommands::GetContentPath(Entry, Registry);
    View.FullId = Entry.Id.ToString();
    View.ShortId = View.FullId.Left(13);
    View.MetaFile = FPath::GetFileName(FString::Format("{}.meta", Entry.SourcePath));
    View.Note = Data.Note;
    View.bNoteFailed = Data.bNoteFailed;
    View.bCanEdit = !Editor.IsPlaying();
    View.bRenaming = Data.bRenaming;
    View.Draft = Data.Draft;

    // The delete's question: what will break
    View.bConfirmingDelete = Data.bConfirmingDelete;
    View.bDeleteBreaks = !Data.References.IsEmpty();
    View.DeleteTitle = View.bDeleteBreaks ? FString::Format("{} {} will break", Data.References.Num(), Data.References.Num() == 1 ? "reference" : "references") : FString::Format("Delete {}?", FPath::GetFileName(Entry.SourcePath));
    View.DeleteText = View.bDeleteBreaks ? FString("They keep pointing at this id and show up in Problems until you fix them. The files go to the project's Saved/Deleted folder, from where they can be put back.")
                                         : FString("Nothing uses it. Its files go to the project's Saved/Deleted folder.");
    View.DeleteButton = View.bDeleteBreaks ? FString("Delete Anyway") : FString("Delete");

    // What points at it, and what it points at
    View.ReferencesTitle = FString::Format("Referenced by \xC2\xB7 {}", Data.References.Num());
    for (const FAssetReference& Reference : Data.References)
    {
        View.References.Add({.Where = Reference.Where, .Field = Reference.Field});
    }
    for (const FAssetId Dependency : Data.Dependencies)
    {
        if (const FAssetEntry* const Used = Registry.Find(Dependency))
        {
            View.Dependencies.Add({.Id = Dependency, .Path = FAssetCommands::GetContentPath(*Used, Registry)});
        }
    }
    return View;
}

void FContentBrowser::StartRename(FContentBrowserData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssetRegistry().Find(Data.Selected);
    if (Entry == nullptr)
    {
        return;
    }
    Data.bRenaming = true;
    Data.bConfirmingDelete = false;
    Data.Draft = FPath::GetBaseFileName(Entry->SourcePath);
}

void FContentBrowser::SetDraft(FContentBrowserData& Data, FStringView Text)
{
    Data.Draft = FString(Text);
    Data.Note.Clear();
}

void FContentBrowser::ConfirmRename(FContentBrowserData& Data, MEditor& Editor)
{
    FContentBrowserSteps::RunOnSelected(Data, Editor, "asset.rename", MCommandArguments().Set("name", Data.Draft));
    Data.bRenaming = Data.bNoteFailed;
}

void FContentBrowser::Duplicate(FContentBrowserData& Data, MEditor& Editor)
{
    FContentBrowserSteps::RunOnSelected(Data, Editor, "asset.duplicate", {});
}

void FContentBrowser::StartMove(FContentBrowserData& Data, MEditor& Editor)
{
    if (const FAssetEntry* const Entry = Editor.GetApplication().GetAssetRegistry().Find(Data.Selected))
    {
        Data.MoveTarget = FContentBrowserSteps::GetFolderOf(Editor, *Entry);
    }
}

TArray<FContentMoveChoiceView> FContentBrowser::GetMoveChoices(const FContentBrowserData& Data, MEditor& Editor)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssetRegistry().Find(Data.Selected);
    const FString Current = Entry != nullptr ? FContentBrowserSteps::GetFolderOf(Editor, *Entry) : FString();
    TArray<FContentMoveChoiceView> Choices;
    for (const FContentFolderView& Folder : FContentBrowserSteps::GatherFolders(Editor))
    {
        Choices.Add({.Label = Folder.Path.IsEmpty() ? FString("Content") : FString::Format("Content/{}", Folder.Path), .Path = Folder.Path, .bCurrent = Folder.Path == Current});
    }
    return Choices;
}

void FContentBrowser::MoveTo(FContentBrowserData& Data, MEditor& Editor, FStringView Folder)
{
    const FAssetEntry* const Entry = Editor.GetApplication().GetAssetRegistry().Find(Data.Selected);
    if (Entry != nullptr && Folder != FContentBrowserSteps::GetFolderOf(Editor, *Entry))
    {
        FContentBrowserSteps::RunOnSelected(Data, Editor, "asset.move", MCommandArguments().Set("folder", Folder));
    }
}

void FContentBrowser::AskDelete(FContentBrowserData& Data)
{
    Data.bConfirmingDelete = true;
    Data.bRenaming = false;
}

void FContentBrowser::ConfirmDelete(FContentBrowserData& Data, MEditor& Editor)
{
    FContentBrowserSteps::RunOnSelected(Data, Editor, "asset.delete", MCommandArguments().Set("force", "true"));
    Data.bConfirmingDelete = false;
}

FRunResult FContentBrowser::CopyId(const FContentBrowserData& Data)
{
    SUI::CopyToClipboard(Data.Selected.ToString());
    return {.Message = FString("Copied the id."), .Kind = EUINotify::Success};
}
#include "Commands/Library/FAssetCommands.h"

#include "Commands/Library/FAssetFiles.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "World/FWorldAssetTypes.h"
#include "World/MWorld.h"

/** The mark between a scene and one of its objects in a reference's place */
static constexpr FStringView ObjectMark = " \xE2\x80\xBA ";

void FAssetCommands::Register(MCommands& Commands, const FAuthoringCommandContext& Context)
{
    const FCommandInput Asset = FCommandInput::MakeRequired(
        "asset", "asset", "The asset's name, its path in Content such as Sprites/Ship, or its id");
    const FCommandInput Folder = FCommandInput::MakeOptional(
        "folder", "folder in Content", "Such as Sprites/Ships; left out, the top of Content");

    FCommandDesc Import("asset.import", "Import Asset");
    Import.Category = "Asset";
    Import.Description = "Copies a file into a folder of Content and makes it an asset with a new id: an image, a "
        "sound, a font, a data or an input file.";
    Import.Inputs = {FCommandInput::MakeRequired("file", "path", "The file to copy"), Folder};
    Import.CanRun = Context.CanEdit;
    Import.Run = MCommands::Bind(&FAssetFiles::Import, Context);
    Commands.Register(MoveTemp(Import));

    FCommandDesc Create("asset.create", "Create Data Asset");
    Create.Category = "Asset";
    Create.Description = "Writes text into a new .toml file in a folder of Content and makes it a data asset with a "
        "new id; a file of that name there already gets _2 after it.";
    Create.Inputs = {
        FCommandInput::MakeRequired("name", "text", "The file's name, without .toml"),
        Folder,
        FCommandInput::MakeOptional("text", "text", "The file's TOML text; left out, an empty file"),
    };
    Create.CanRun = Context.CanEdit;
    Create.Run = MCommands::Bind(&FAssetFiles::Create, Context);
    Commands.Register(MoveTemp(Create));

    FCommandDesc Rename("asset.rename", "Rename Asset");
    Rename.Category = "Asset";
    Rename.Description = "Renames an asset's file, and its .meta file with it, so it keeps its id and every reference "
        "to it.";
    Rename.Inputs = {Asset, FCommandInput::MakeRequired("name", "text", "The new name, without the extension")};
    Rename.CanRun = Context.CanEdit;
    Rename.Run = MCommands::Bind(&FAssetFiles::Rename, Context);
    Commands.Register(MoveTemp(Rename));

    FCommandDesc Duplicate("asset.duplicate", "Duplicate Asset");
    Duplicate.Category = "Asset";
    Duplicate.Description = "Copies an asset beside it, named with _2 after it, with a new id. The copy of a module's "
        "asset goes into the project, where it can change.";
    Duplicate.Inputs = {Asset};
    Duplicate.CanRun = Context.CanEdit;
    Duplicate.Run = MCommands::Bind(&FAssetFiles::Duplicate, Context);
    Commands.Register(MoveTemp(Duplicate));

    FCommandDesc Move("asset.move", "Move Asset");
    Move.Category = "Asset";
    Move.Description = "Moves an asset to another folder of Content; it keeps its id and every reference to it.";
    Move.Inputs = {Asset, Folder};
    Move.CanRun = Context.CanEdit;
    Move.Run = MCommands::Bind(&FAssetFiles::Move, Context);
    Commands.Register(MoveTemp(Move));

    FCommandDesc Delete("asset.delete", "Delete Asset");
    Delete.Category = "Asset";
    Delete.Description = "Moves an asset's files to the project's Saved/Deleted folder. Refuses while something points "
        "at it, unless --force is given.";
    Delete.Inputs = {Asset, FCommandInput::MakeOptional("force", "bool", "Delete even when references will break")};
    Delete.bDestructive = true;
    Delete.CanRun = Context.CanEdit;
    Delete.Run = MCommands::Bind(&FAssetFiles::Delete, Context);
    Commands.Register(MoveTemp(Delete));

    FCommandDesc Cook("asset.cook", "Cook Assets");
    Cook.Category = "Asset";
    Cook.Description = "Cooks one model, or every model of the project: reads each .glb as loading would and "
        "compresses its images, so loads read the result instead. Models already cooked as they are now are skipped.";
    Cook.Inputs = {
        FCommandInput::MakeOptional("asset", "asset",
            "The model's name, its path in Content, or its id; left out, every model"),
    };
    Cook.Run = MCommands::Bind(&FAssetFiles::Cook, Context);
    Commands.Register(MoveTemp(Cook));
}

TArray<FAssetReference> FAssetCommands::FindReferences(FAssetId Id, const FAuthoringCommandContext& Context)
{
    TArray<FAssetReference> References;
    if (Context.Assets == nullptr || !Id.IsValid())
    {
        return References;
    }
    const FString IdText = Id.ToString();

    // The scenes' objects, and the data and input files
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (Entry.Id == Id)
        {
            continue;
        }
        const FString Path = Context.Assets->GetDisplayPath(Entry);
        const bool bFolderAsset = Context.Assets->IsFolderAsset(Entry.Type);
        for (const FString& Text : FAssetFiles::ReadTexts(Entry, Context))
        {
            for (const FAssetFiles::FTextReference& Found : FAssetFiles::FindInText(Text, IdText, bFolderAsset))
            {
                const FString Place = bFolderAsset
                    ? FString::Format("{}{}{}", Path, ObjectMark, Found.ObjectName)
                    : Path;
                References.Add(FAssetReference(Place, Found.Field, Entry.Id));
            }
        }
    }

    // An untitled open scene has no file yet, but its entities count
    const MSceneDocument* const Scene = FAssetFiles::FindOpenScene(Context);
    if (Scene != nullptr && Scene->IsUntitled() && Context.Types != nullptr)
    {
        for (const MEntity Entity : Scene->GetWorld().GetAuthoredEntities())
        {
            const FString Text = FScene::WriteObject(Entity, *Context.Types);
            for (const FAssetFiles::FTextReference& Found : FAssetFiles::FindInText(Text, IdText, true))
            {
                const FString Place = FString::Format("Untitled scene{}{}", ObjectMark, Found.ObjectName);
                References.Add(FAssetReference(Place, Found.Field));
            }
        }
    }

    // The project file names the startup scene
    if (Context.ProjectFile.IsEmpty())
    {
        return References;
    }
    if (const TResult<FString> Text = FFileSystem::ReadTextFile(Context.ProjectFile); Text.IsOk())
    {
        for (const FAssetFiles::FTextReference& Found : FAssetFiles::FindInText(Text.GetValue(), IdText))
        {
            References.Add(FAssetReference("Project Settings", Found.Field));
        }
    }
    return References;
}

TArray<FAssetId> FAssetCommands::FindDependencies(FAssetId Id, const FAuthoringCommandContext& Context)
{
    TArray<FAssetId> Dependencies;
    const FAssetEntry* const Entry = Context.Assets != nullptr ? Context.Assets->FindAsset(Id) : nullptr;
    if (Entry == nullptr)
    {
        return Dependencies;
    }
    const TArray<FString> Texts = FAssetFiles::ReadTexts(*Entry, Context);
    for (const FAssetEntry& Other : Context.Assets->GetEntries())
    {
        const FString OtherId = Other.Id.ToString();
        for (const FString& Text : Texts)
        {
            if (Other.Id != Id && Text.Contains(OtherId, ECaseSensitivity::Insensitive)
                && !FAssetFiles::FindInText(Text, OtherId, Context.Assets->IsFolderAsset(Entry->Type)).IsEmpty())
            {
                Dependencies.Add(Other.Id);
                break;
            }
        }
    }
    return Dependencies;
}

TResult<void> FAssetCommands::CheckName(FStringView Name, FStringView Noun)
{
    const FStringView Trimmed = Name.TrimStartAndEnd();
    if (Trimmed.IsEmpty() || Trimmed != Name || Name == "." || Name == ".." || Name.Contains("/") || Name.Contains("\\")
        || Name.Contains(":"))
    {
        return MakeError("'{}' cannot name {}: give a name without slashes or colons.", Name, Noun);
    }
    return {};
}

TResult<FString> FAssetCommands::CheckFolder(FStringView Folder, const MAssetRegistry& Assets)
{
    // The path people see starts with Content, which may be left out
    FString Normalized = FPath::Normalize(Folder);
    if (Normalized == "Content")
    {
        return FString();
    }
    if (Normalized.StartsWith("Content/"))
    {
        Normalized = FString(Normalized.View().Mid(FStringView("Content/").Len()));
    }
    else
    {
        for (const FModuleContent& Content : Assets.GetModuleContent())
        {
            if (Normalized == Content.Module || Normalized.StartsWith(FString::Format("{}/", Content.Module)))
            {
                return MakeError("'{}' belongs to the module {}, whose files cannot change. For a folder of the project, "
                                 "give Content/{}.", Folder, Content.Module, Normalized);
            }
        }
    }
    if (Normalized.Contains("..") || Normalized.Contains(":") || Normalized.StartsWith("/"))
    {
        return MakeError("'{}' is not a folder in Content: give a path such as Sprites/Ships.", Normalized);
    }
    return Normalized;
}

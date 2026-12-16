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

void FAssetCommands::Register(MCommands& Commands, const FAssetCommandContext& Context)
{
    const FCommandInput Asset{.Name = "asset",
        .Type = "asset",
        .bRequired = true,
        .Description = "The asset's name, its path in Content such as Sprites/Ship, or its id"};
    const FCommandInput Folder{.Name = "folder",
        .Type = "folder in Content",
        .Description = "Such as Sprites/Ships; left out, the top of Content"};
    Commands.Register({.Id = "asset.import",
        .Title = "Import Asset",
        .Category = "Asset",
        .Description = "Copies a file into a folder of Content and makes it an asset with a new id: an image, a "
                       "sound, a font, a data or an input file.",
        .Inputs = {{.Name = "file", .Type = "path", .bRequired = true, .Description = "The file to copy"}, Folder},
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&FAssetFiles::Import, Context)});
    Commands.Register({.Id = "asset.create",
        .Title = "Create Data Asset",
        .Category = "Asset",
        .Description = "Writes text into a new .toml file in a folder of Content and makes it a data asset with a new "
                       "id; a file of that name there already gets _2 after it.",
        .Inputs = {{.Name = "name", .Type = "text", .bRequired = true, .Description = "The file's name, without .toml"},
            Folder,
            {.Name = "text", .Type = "text", .Description = "The file's TOML text; left out, an empty file"}},
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&FAssetFiles::Create, Context)});
    Commands.Register({.Id = "asset.rename",
        .Title = "Rename Asset",
        .Category = "Asset",
        .Description = "Renames an asset's file, and its .meta file with it, so it keeps its id and every reference to "
                       "it.",
        .Inputs = {Asset,
            {.Name = "name",
                .Type = "text",
                .bRequired = true,
                .Description = "The new name, without the extension"}},
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&FAssetFiles::Rename, Context)});
    Commands.Register({.Id = "asset.duplicate",
        .Title = "Duplicate Asset",
        .Category = "Asset",
        .Description = "Copies an asset beside it, named with _2 after it, with a new id. The copy of a module's asset goes "
                       "into the project, where it can change.",
        .Inputs = {Asset},
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&FAssetFiles::Duplicate, Context)});
    Commands.Register({.Id = "asset.move",
        .Title = "Move Asset",
        .Category = "Asset",
        .Description = "Moves an asset to another folder of Content; it keeps its id and every reference to it.",
        .Inputs = {Asset, Folder},
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&FAssetFiles::Move, Context)});
    Commands.Register({.Id = "asset.delete",
        .Title = "Delete Asset",
        .Category = "Asset",
        .Description = "Moves an asset's files to the project's Saved/Deleted folder. Refuses while something points "
                       "at it, unless --force is given.",
        .Inputs = {Asset, {.Name = "force", .Type = "bool", .Description = "Delete even when references will break"}},
        .bDestructive = true,
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&FAssetFiles::Delete, Context)});
    Commands.Register({.Id = "asset.cook",
        .Title = "Cook Assets",
        .Category = "Asset",
        .Description = "Cooks one model, or every model of the project: reads each .glb as loading would and "
                       "compresses its images, so loads read the result instead. Models already cooked as they are "
                       "now are skipped.",
        .Inputs = {{.Name = "asset",
            .Type = "asset",
            .Description = "The model's name, its path in Content, or its id; left out, every model"}},
        .Run = MCommands::Bind(&FAssetFiles::Cook, Context)});
}

TArray<FAssetReference> FAssetCommands::FindReferences(FAssetId Id, const FAssetCommandContext& Context)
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
                References.Add({Place, Found.Field, Entry.Id});
            }
        }
    }

    // An untitled open scene has no file yet, but its entities count
    if (Context.Scene != nullptr && Context.Scene->IsUntitled() && Context.Types != nullptr)
    {
        for (const MEntity Entity : Context.Scene->GetWorld().GetAuthoredEntities())
        {
            const FString Text = FScene::WriteObject(Entity, *Context.Types);
            for (const FAssetFiles::FTextReference& Found : FAssetFiles::FindInText(Text, IdText, true))
            {
                References.Add({FString::Format("Untitled scene{}{}", ObjectMark, Found.ObjectName), Found.Field});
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
            References.Add({FString("Project Settings"), Found.Field});
        }
    }
    return References;
}

TArray<FAssetId> FAssetCommands::FindDependencies(FAssetId Id, const FAssetCommandContext& Context)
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

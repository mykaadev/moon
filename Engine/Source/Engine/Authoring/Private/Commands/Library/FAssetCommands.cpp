#include "Commands/Library/FAssetCommands.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "AssetImport/Library/FCook.h"
#include "Assets/Library/FCookedFile.h"
#include "Assets/Library/FAssetTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "SceneEditing/MSceneDocument.h"
#include "Components/MComponentRegistry.h"
#include "Scenes/Library/FScene.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogCook{"Cook"};

void FAssetCommands::Register(MCommands& Commands, const FAssetCommandContext& Context)
{
    const TFunction<bool()> CanEdit = Context.CanEdit;
    const FCommandInput Asset{.Name = "asset", .Type = "asset id or path", .bRequired = true, .Description = "The asset's id, or its path in Content such as Sprites/Ship.png"};
    const FCommandInput Folder{.Name = "folder", .Type = "folder in Content", .Description = "Such as Sprites/Ships; left out, the top of Content"};
    Commands.Register({
        .Id = "asset.import",
        .Title = "Import Asset",
        .Category = "Asset",
        .Description = "Copies a file into a folder of Content and makes it an asset with a new id: an image, a sound, a font, a data or an input file.",
        .Inputs = {{.Name = "file", .Type = "path", .bRequired = true, .Description = "The file to copy"}, Folder},
        .CanRun = CanEdit,
        .Run = [Context](const MCommandArguments& Arguments)
        {
            return Import(Arguments, Context);
        },
    });
    Commands.Register({
        .Id = "asset.rename",
        .Title = "Rename Asset",
        .Category = "Asset",
        .Description = "Renames an asset's file, and its .meta file with it, so it keeps its id and every reference to it.",
        .Inputs = {Asset, {.Name = "name", .Type = "FString", .bRequired = true, .Description = "The new name, without the extension"}},
        .CanRun = CanEdit,
        .Run = [Context](const MCommandArguments& Arguments)
        {
            return Rename(Arguments, Context);
        },
    });
    Commands.Register({
        .Id = "asset.duplicate",
        .Title = "Duplicate Asset",
        .Category = "Asset",
        .Description = "Copies an asset beside it, named with _2 after it, with a new id.",
        .Inputs = {Asset},
        .CanRun = CanEdit,
        .Run = [Context](const MCommandArguments& Arguments)
        {
            return Duplicate(Arguments, Context);
        },
    });
    Commands.Register({
        .Id = "asset.move",
        .Title = "Move Asset",
        .Category = "Asset",
        .Description = "Moves an asset to another folder of Content; it keeps its id and every reference to it.",
        .Inputs = {Asset, Folder},
        .CanRun = CanEdit,
        .Run = [Context](const MCommandArguments& Arguments)
        {
            return Move(Arguments, Context);
        },
    });
    Commands.Register({
        .Id = "asset.delete",
        .Title = "Delete Asset",
        .Category = "Asset",
        .Description = "Moves an asset's files to the project's Saved/Deleted folder. Refuses while something points at it, unless --force is given.",
        .Inputs = {Asset, {.Name = "force", .Type = "bool", .Description = "Delete even when references will break"}},
        .bDestructive = true,
        .CanRun = CanEdit,
        .Run = [Context](const MCommandArguments& Arguments)
        {
            return Delete(Arguments, Context);
        },
    });
    Commands.Register({
        .Id = "asset.cook",
        .Title = "Cook Assets",
        .Category = "Asset",
        .Description = "Cooks one model, or every model of the project: reads each .glb as loading would and compresses its images, so loads read the result instead. Models already cooked as they are now are skipped.",
        .Inputs = {{.Name = "asset", .Type = "asset id or path", .Description = "The model's id, or its path in Content; left out, every model"}},
        .Run = [Context](const MCommandArguments& Arguments)
        {
            return Cook(Arguments, Context);
        },
    });
}

void FAssetCommands::Unregister(MCommands& Commands)
{
    for (const FStringView Id : {"asset.import", "asset.rename", "asset.duplicate", "asset.move", "asset.delete", "asset.cook"})
    {
        Commands.Unregister(Id);
    }
}

FString FAssetCommands::GetContentPath(const FAssetEntry& Entry, const MAssetRegistry& Assets)
{
    const FString Content = FPath::Normalize(Assets.GetContentDirectory());
    const FString Source = FPath::Normalize(Entry.SourcePath);
    return Source.StartsWith(Content) && Source.Len() > Content.Len() ? FString(Source.View().Mid(Content.Len() + 1)) : Source;
}

TResult<FAssetEntry> FAssetCommands::FindAsset(FStringView Text, const MAssetRegistry& Assets)
{
    // An id, or a path in Content; a scene also answers to its folder, such as Scenes/Arena
    if (const TOptional<FAssetId> Id = FAssetId::Parse(Text); Id.IsSet())
    {
        if (const FAssetEntry* const Entry = Assets.Find(Id.GetValue()))
        {
            return *Entry;
        }
        return MakeError("No asset has the id {}.", Text);
    }
    const FString Wanted = FPath::Normalize(Text);
    for (const FAssetEntry& Entry : Assets.GetEntries())
    {
        const FString Path = GetContentPath(Entry, Assets);
        if (Path == Wanted || (IsFolderAsset(Entry.Type) && FPath::GetDirectory(Path) == Wanted))
        {
            return Entry;
        }
    }
    return MakeError("No asset is at '{}' in Content. Give its id, or its path such as Sprites/Ship.png.", Text);
}

bool FAssetCommands::IsFolderAsset(EAssetType Type)
{
    return Type == EAssetType::Scene || Type == EAssetType::Prefab;
}

bool FAssetCommands::IsOpenScene(const FAssetEntry& Entry, const FAssetCommandContext& Context)
{
    return Entry.Type == EAssetType::Scene && Context.Scene != nullptr && !Context.Scene->IsUntitled() && FPath::Normalize(Context.Scene->GetSceneFile()) == FPath::Normalize(Entry.SourcePath);
}

TArray<FAssetCommands::FTextReference> FAssetCommands::FindInText(FStringView Text, FStringView IdText)
{
    // Line by line: a [Table] header names the section, Name in [Object] names the object
    TArray<FTextReference> Found;
    FString Section;
    FString ObjectName;
    for (const FString& Line : FString(Text).Split("\n"))
    {
        const FStringView Trimmed = Line.View().TrimStartAndEnd();
        if (Trimmed.StartsWith("["))
        {
            FString Header(Trimmed);
            Header = Header.Replace("[", "").Replace("]", "");
            Section = Header.StartsWith("Components.") ? FString(Header.View().Mid(11)) : Header;
            continue;
        }
        const int32 Equals = Trimmed.Find("=");
        if (Equals == IndexNone)
        {
            continue;
        }
        const FStringView Key = Trimmed.Left(Equals).TrimStartAndEnd();
        if (Section == "Object" && Key == "Name")
        {
            ObjectName = FString(Trimmed.Mid(Equals + 1).TrimStartAndEnd()).Replace("\"", "");
        }
        if (Trimmed.Contains(IdText, ECaseSensitivity::Insensitive))
        {
            Found.Add({ObjectName, Section.IsEmpty() ? FString(Key) : FString::Format("{}.{}", Section, Key)});
        }
    }
    return Found;
}

TArray<FString> FAssetCommands::ReadSceneTexts(const FAssetEntry& Entry, const FAssetCommandContext& Context)
{
    // The open scene as it is now, with its unsaved changes; any other scene from its files
    TArray<FString> Texts;
    if (IsOpenScene(Entry, Context) && Context.Types != nullptr)
    {
        for (const MEntity Entity : FScene::GetObjectEntities(Context.Scene->GetWorld()))
        {
            Texts.Add(FScene::WriteObject(Entity, *Context.Types, Context.Scene->GetPrefabs()));
        }
        return Texts;
    }
    if (TResult<TArray<FString>> Read = FScene::ReadObjectFiles(Entry.SourcePath); Read.IsOk())
    {
        Texts = Read.StealValue();
    }
    return Texts;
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
        if (IsFolderAsset(Entry.Type))
        {
            const FString Scene = FPath::GetDirectory(GetContentPath(Entry, *Context.Assets));
            for (const FString& Text : ReadSceneTexts(Entry, Context))
            {
                for (const FTextReference& Found : FindInText(Text, IdText))
                {
                    References.Add({FString::Format("{} \xE2\x80\xBA {}", Scene, Found.ObjectName), Found.Field});
                }
            }
        }
        else if (Entry.Type == EAssetType::Data || Entry.Type == EAssetType::InputActions)
        {
            if (const TResult<FString> Text = FFileSystem::ReadTextFile(Entry.SourcePath); Text.IsOk())
            {
                for (const FTextReference& Found : FindInText(Text.GetValue(), IdText))
                {
                    References.Add({GetContentPath(Entry, *Context.Assets), Found.Field});
                }
            }
        }
    }

    // An untitled open scene has no file yet, but its entities count
    if (Context.Scene != nullptr && Context.Scene->IsUntitled() && Context.Types != nullptr)
    {
        for (const MEntity Entity : Context.Scene->GetWorld().GetAuthoredEntities())
        {
            for (const FTextReference& Found : FindInText(FScene::WriteObject(Entity, *Context.Types), IdText))
            {
                References.Add({FString::Format("Untitled scene \xE2\x80\xBA {}", Found.ObjectName), Found.Field});
            }
        }
    }

    // The project file names the startup scene
    if (!Context.ProjectFile.IsEmpty())
    {
        if (const TResult<FString> Text = FFileSystem::ReadTextFile(Context.ProjectFile); Text.IsOk())
        {
            for (const FTextReference& Found : FindInText(Text.GetValue(), IdText))
            {
                References.Add({FPath::GetFileName(Context.ProjectFile), Found.Field});
            }
        }
    }
    return References;
}

TArray<FAssetId> FAssetCommands::FindDependencies(FAssetId Id, const FAssetCommandContext& Context)
{
    TArray<FAssetId> Dependencies;
    const FAssetEntry* const Entry = Context.Assets != nullptr ? Context.Assets->Find(Id) : nullptr;
    if (Entry == nullptr)
    {
        return Dependencies;
    }
    TArray<FString> Texts;
    if (IsFolderAsset(Entry->Type))
    {
        Texts = ReadSceneTexts(*Entry, Context);
    }
    else if (Entry->Type == EAssetType::Data || Entry->Type == EAssetType::InputActions)
    {
        if (TResult<FString> Text = FFileSystem::ReadTextFile(Entry->SourcePath); Text.IsOk())
        {
            Texts.Add(Text.StealValue());
        }
    }
    for (const FAssetEntry& Other : Context.Assets->GetEntries())
    {
        const FString OtherId = Other.Id.ToString();
        for (const FString& Text : Texts)
        {
            if (Other.Id != Id && Text.Contains(OtherId, ECaseSensitivity::Insensitive))
            {
                Dependencies.Add(Other.Id);
                break;
            }
        }
    }
    return Dependencies;
}

bool FAssetCommands::IsValidName(FStringView Name)
{
    const FStringView Trimmed = Name.TrimStartAndEnd();
    return !Trimmed.IsEmpty() && Trimmed == Name && Trimmed != "." && Trimmed != ".." && !Name.Contains("/") && !Name.Contains("\\") && !Name.Contains(":");
}

FString FAssetCommands::FindFreePath(FStringView Directory, FStringView Base, FStringView Extension)
{
    FString Path = FPath::Combine(Directory, FString::Format("{}{}", Base, Extension));
    for (int32 Number = 2; FFileSystem::Exists(Path) || FFileSystem::Exists(FAssetMetaFile::GetMetaPath(Path)); ++Number)
    {
        Path = FPath::Combine(Directory, FString::Format("{}_{}{}", Base, Number, Extension));
    }
    return Path;
}

TResult<FAssetEntry> FAssetCommands::GetAsset(const MCommandArguments& Arguments, const FAssetCommandContext& Context, bool bNotOpenScene)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no assets.");
    }
    TResult<FAssetEntry> Entry = FindAsset(*Arguments.Find("asset"), *Context.Assets);
    if (Entry.IsOk() && bNotOpenScene && IsOpenScene(Entry.GetValue(), Context))
    {
        return MakeError("{} is the open scene: open another scene first.", GetContentPath(Entry.GetValue(), *Context.Assets));
    }
    return Entry;
}

TResult<void> FAssetCommands::MoveFiles(const FAssetEntry& Entry, FStringView NewSource)
{
    if (IsFolderAsset(Entry.Type))
    {
        // The scene's folder moves, then the scene file and its .meta take the folder's name
        const FString OldFolder = FPath::GetDirectory(Entry.SourcePath);
        const FString NewFolder = FPath::GetDirectory(NewSource);
        if (const TResult<void> Made = FFileSystem::CreateDirectories(FPath::GetDirectory(NewFolder)); Made.IsError())
        {
            return Made.GetError();
        }
        if (const TResult<void> Moved = FFileSystem::Move(OldFolder, NewFolder); Moved.IsError())
        {
            return Moved.GetError();
        }
        const FString MovedSource = FPath::Combine(NewFolder, FPath::GetFileName(Entry.SourcePath));
        if (MovedSource == NewSource)
        {
            return {};
        }
        if (const TResult<void> Renamed = FFileSystem::Move(MovedSource, NewSource); Renamed.IsError())
        {
            return Renamed.GetError();
        }
        return FFileSystem::Move(FAssetMetaFile::GetMetaPath(MovedSource), FAssetMetaFile::GetMetaPath(NewSource));
    }

    // Any other asset: the source file, then its .meta
    if (const TResult<void> Made = FFileSystem::CreateDirectories(FPath::GetDirectory(NewSource)); Made.IsError())
    {
        return Made.GetError();
    }
    if (FFileSystem::Exists(NewSource) || FFileSystem::Exists(FAssetMetaFile::GetMetaPath(NewSource)))
    {
        return MakeError("'{}' exists already.", NewSource);
    }
    if (const TResult<void> Moved = FFileSystem::Move(Entry.SourcePath, NewSource); Moved.IsError())
    {
        return Moved.GetError();
    }
    return FFileSystem::Move(FAssetMetaFile::GetMetaPath(Entry.SourcePath), FAssetMetaFile::GetMetaPath(NewSource));
}

TResult<void> FAssetCommands::CopyDirectory(FStringView From, FStringView To)
{
    if (FFileSystem::Exists(To))
    {
        return MakeError("'{}' exists already.", To);
    }
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(From, true);
    if (Files.IsError())
    {
        return Files.GetError();
    }
    if (const TResult<void> Made = FFileSystem::CreateDirectories(To); Made.IsError())
    {
        return Made.GetError();
    }
    const FString Root = FPath::Normalize(From);
    for (const FString& File : Files.GetValue())
    {
        const FString Relative(FPath::Normalize(File).View().Mid(Root.Len() + 1));
        const FString Target = FPath::Combine(To, Relative);
        if (const TResult<void> Made = FFileSystem::CreateDirectories(FPath::GetDirectory(Target)); Made.IsError())
        {
            return Made.GetError();
        }
        if (const TResult<void> Copied = FFileSystem::CopyFile(File, Target); Copied.IsError())
        {
            return Copied.GetError();
        }
    }
    return {};
}

TResult<FString> FAssetCommands::GetFolder(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const FString* const Given = Arguments.Find("folder");
    const FString Folder = Given != nullptr ? FPath::Normalize(*Given) : FString();
    if (Folder.Contains("..") || Folder.Contains(":") || Folder.StartsWith("/"))
    {
        return MakeError("'{}' is not a folder in Content: give a path such as Sprites/Ships.", Folder);
    }
    return Folder.IsEmpty() ? FString(Context.Assets->GetContentDirectory()) : FPath::Combine(Context.Assets->GetContentDirectory(), Folder);
}

TResult<FCommandResult> FAssetCommands::Import(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no content folder.");
    }
    const FString& File = *Arguments.Find("file");
    if (!FFileSystem::IsFile(File))
    {
        return MakeError("There is no file at '{}'.", File);
    }
    const TOptional<EAssetType> Type = FAssetTypes::FromFileExtension(FPath::GetExtension(File));
    if (!Type.IsSet() || IsFolderAsset(Type.GetValue()))
    {
        return MakeError("'{}' is not a kind of file that can be imported: give an image (.png), a font (.ttf), data (.toml) or input (.input). Scenes and prefabs are made in the editor.", FPath::GetFileName(File));
    }
    const TResult<FString> Folder = GetFolder(Arguments, Context);
    if (Folder.IsError())
    {
        return Folder.GetError();
    }
    if (const TResult<void> Made = FFileSystem::CreateDirectories(*Folder); Made.IsError())
    {
        return Made.GetError();
    }
    const FString Extension = FPath::GetExtension(File);
    const FString Target = FindFreePath(*Folder, FPath::GetBaseFileName(File), FString::Format(".{}", Extension));
    if (const TResult<void> Copied = FFileSystem::CopyFile(File, Target); Copied.IsError())
    {
        return Copied.GetError();
    }
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = Type.GetValue();
    if (const TResult<void> Saved = FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(Target)); Saved.IsError())
    {
        return Saved.GetError();
    }
    if (Context.OnChanged)
    {
        Context.OnChanged();
    }
    return FCommandResult{.Message = FString::Format("Imported {} as {} {}.", FPath::GetFileName(Target), FAssetTypes::GetName(Meta.Type), Meta.Id.ToString())};
}

TResult<FCommandResult> FAssetCommands::Rename(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    if (Entry.IsError())
    {
        return Entry.GetError();
    }
    const FString& Name = *Arguments.Find("name");
    if (!IsValidName(Name))
    {
        return MakeError("'{}' cannot name a file: give a name without slashes or colons.", Name);
    }
    const FString Extension = FPath::GetExtension(Entry->SourcePath);
    const FString Dot = Extension.IsEmpty() ? FString() : FString::Format(".{}", Extension);
    const FString NewSource = IsFolderAsset(Entry->Type)
        ? FPath::Combine(FPath::Combine(FPath::GetDirectory(FPath::GetDirectory(Entry->SourcePath)), Name), FString::Format("{}{}", Name, Dot))
        : FPath::Combine(FPath::GetDirectory(Entry->SourcePath), FString::Format("{}{}", Name, Dot));
    if (FPath::Normalize(NewSource) == FPath::Normalize(Entry->SourcePath))
    {
        return FCommandResult{.Message = "The asset has that name already."};
    }
    const FString OldPath = GetContentPath(*Entry, *Context.Assets);
    if (const TResult<void> Moved = MoveFiles(*Entry, NewSource); Moved.IsError())
    {
        return Moved.GetError();
    }
    if (Context.OnChanged)
    {
        Context.OnChanged();
    }
    return FCommandResult{.Message = FString::Format("Renamed {} to {}; it keeps its id {}.", OldPath, Name, Entry->Id.ToString())};
}

TResult<FCommandResult> FAssetCommands::Duplicate(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, false);
    if (Entry.IsError())
    {
        return Entry.GetError();
    }
    const FString Extension = FPath::GetExtension(Entry->SourcePath);
    const FString Dot = Extension.IsEmpty() ? FString() : FString::Format(".{}", Extension);
    const FString Base = FPath::GetBaseFileName(Entry->SourcePath);
    FString NewSource;
    if (IsFolderAsset(Entry->Type))
    {
        // A copy of the whole folder, whose scene file and .meta then take the new name
        const FString OldFolder = FPath::GetDirectory(Entry->SourcePath);
        const FString NewFolder = FindFreePath(FPath::GetDirectory(OldFolder), Base, "");
        if (const TResult<void> Copied = CopyDirectory(OldFolder, NewFolder); Copied.IsError())
        {
            return Copied.GetError();
        }
        const FString CopiedSource = FPath::Combine(NewFolder, FPath::GetFileName(Entry->SourcePath));
        NewSource = FPath::Combine(NewFolder, FString::Format("{}{}", FPath::GetFileName(NewFolder), Dot));
        if (const TResult<void> Renamed = FFileSystem::Move(CopiedSource, NewSource); Renamed.IsError())
        {
            return Renamed.GetError();
        }
        if (const TResult<void> Removed = FFileSystem::DeleteFile(FAssetMetaFile::GetMetaPath(CopiedSource)); Removed.IsError())
        {
            return Removed.GetError();
        }
    }
    else
    {
        NewSource = FindFreePath(FPath::GetDirectory(Entry->SourcePath), Base, Dot);
        if (const TResult<void> Copied = FFileSystem::CopyFile(Entry->SourcePath, NewSource); Copied.IsError())
        {
            return Copied.GetError();
        }
    }

    // The copy is a new asset, with an id of its own
    FAssetMeta Meta;
    Meta.Id = FAssetId::New();
    Meta.Type = Entry->Type;
    if (const TResult<void> Saved = FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(NewSource)); Saved.IsError())
    {
        return Saved.GetError();
    }
    if (Context.OnChanged)
    {
        Context.OnChanged();
    }
    return FCommandResult{.Message = FString::Format("Duplicated {} as {}, with the new id {}.", GetContentPath(*Entry, *Context.Assets), FPath::GetFileName(NewSource), Meta.Id.ToString())};
}

TResult<FCommandResult> FAssetCommands::Move(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    if (Entry.IsError())
    {
        return Entry.GetError();
    }
    const TResult<FString> FolderPath = GetFolder(Arguments, Context);
    if (FolderPath.IsError())
    {
        return FolderPath.GetError();
    }
    const FString& Target = *FolderPath;
    const FString* const Given = Arguments.Find("folder");
    const FString Folder = Given != nullptr ? FPath::Normalize(*Given) : FString();
    const FString NewSource = IsFolderAsset(Entry->Type)
        ? FPath::Combine(FPath::Combine(Target, FPath::GetFileName(FPath::GetDirectory(Entry->SourcePath))), FPath::GetFileName(Entry->SourcePath))
        : FPath::Combine(Target, FPath::GetFileName(Entry->SourcePath));
    if (FPath::Normalize(NewSource) == FPath::Normalize(Entry->SourcePath))
    {
        return FCommandResult{.Message = "The asset is in that folder already."};
    }
    const FString OldPath = GetContentPath(*Entry, *Context.Assets);
    if (const TResult<void> Moved = MoveFiles(*Entry, NewSource); Moved.IsError())
    {
        return Moved.GetError();
    }
    if (Context.OnChanged)
    {
        Context.OnChanged();
    }
    return FCommandResult{.Message = FString::Format("Moved {} to {}; it keeps its id {}.", OldPath, Folder.IsEmpty() ? FString("Content") : Folder, Entry->Id.ToString())};
}

TResult<FCommandResult> FAssetCommands::Delete(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    if (Entry.IsError())
    {
        return Entry.GetError();
    }

    // Something that still points at the asset would break, so it takes --force
    const TArray<FAssetReference> References = FindReferences(Entry->Id, Context);
    const FString* const Force = Arguments.Find("force");
    if (!References.IsEmpty() && (Force == nullptr || *Force != "true"))
    {
        TArray<FString> Places;
        for (int32 Index = 0; Index < FMath::Min(References.Num(), 3); ++Index)
        {
            Places.Add(FString::Format("{} ({})", References[Index].Where, References[Index].Field));
        }
        return MakeError("{} {} will break: {}{}. Add --force to delete anyway.", References.Num(), References.Num() == 1 ? "reference" : "references", FString::Join(Places, ", "), References.Num() > 3 ? ", ..." : "");
    }

    // The files go to Saved/Deleted, under the same path, so they can be put back by hand
    const FString Path = GetContentPath(*Entry, *Context.Assets);
    const FString Deleted = FPath::Combine(FPath::Combine(FPath::GetDirectory(FPath::Normalize(Context.Assets->GetContentDirectory())), "Saved"), "Deleted");
    const FString Extension = FPath::GetExtension(Entry->SourcePath);
    const FString Dot = Extension.IsEmpty() ? FString() : FString::Format(".{}", Extension);
    FString NewSource;
    if (IsFolderAsset(Entry->Type))
    {
        const FString ScenePath = FPath::GetDirectory(Path);
        const FString Folder = FindFreePath(FPath::Combine(Deleted, FPath::GetDirectory(ScenePath)), FPath::GetFileName(ScenePath), "");
        NewSource = FPath::Combine(Folder, FPath::GetFileName(Entry->SourcePath));
    }
    else
    {
        NewSource = FindFreePath(FPath::Combine(Deleted, FPath::GetDirectory(Path)), FPath::GetBaseFileName(Entry->SourcePath), Dot);
    }
    if (const TResult<void> Moved = MoveFiles(*Entry, NewSource); Moved.IsError())
    {
        return Moved.GetError();
    }
    if (Context.OnChanged)
    {
        Context.OnChanged();
    }
    const FString Broken = References.IsEmpty() ? FString() : FString::Format(" {} {} now point at nothing.", References.Num(), References.Num() == 1 ? "reference" : "references");
    return FCommandResult{.Message = FString::Format("Deleted {}: its files are in Saved/Deleted.{}", Path, Broken)};
}

TResult<FCommandResult> FAssetCommands::Cook(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("There is no project, so there is nothing to cook.");
    }

    // The one model asked for, or every model that can be cooked
    TArray<FString> Models;
    if (const FString* const Asset = Arguments.Find("asset"); Asset != nullptr && !Asset->IsEmpty())
    {
        const TResult<FAssetEntry> Entry = FindAsset(*Asset, *Context.Assets);
        if (Entry.IsError())
        {
            return Entry.GetError();
        }
        if (Entry.GetValue().Type != EAssetType::Mesh || !FCookedFile::CanCook(Entry.GetValue().SourcePath))
        {
            return MakeError("'{}' is not a .glb model, and only those are cooked.", *Asset);
        }
        Models.Add(Entry.GetValue().SourcePath);
    }
    else
    {
        for (const FAssetEntry& Entry : Context.Assets->GetEntries())
        {
            if (Entry.Type == EAssetType::Mesh && FCookedFile::CanCook(Entry.SourcePath))
            {
                Models.Add(Entry.SourcePath);
            }
        }
    }

    // A model that cannot be cooked does not stop the others; every failure is reported at the end
    MJobSystem Jobs(MJobSystem::GetDefaultWorkerCount());
    const FString Directory = FCookedFile::GetDirectory(Context.Assets->GetContentDirectory());
    TArray<FString> Failures;
    int32 Cooked = 0;
    int64 SourceBytes = 0;
    int64 CookedBytes = 0;
    double Milliseconds = 0.0;
    for (const FString& Model : Models)
    {
        const TResult<FCook::FReport> Report = FCook::CookModel(Model, Directory, Jobs);
        if (Report.IsError())
        {
            Failures.Add(FString::Format("{}: {}", FPath::GetFileName(Model), Report.GetError().Message));
            continue;
        }
        FLog::Info(LogCook, "{}", FCook::Describe(Report.GetValue()));
        Cooked += Report.GetValue().bUpToDate ? 0 : 1;
        SourceBytes += Report.GetValue().bUpToDate ? 0 : Report.GetValue().SourceBytes;
        CookedBytes += Report.GetValue().CookedBytes;
        Milliseconds += Report.GetValue().Milliseconds;
    }
    const int32 UpToDate = Models.Num() - Cooked - Failures.Num();
    const FString Summary = FString::Format("Cooked {} of {} models ({} up to date), {:.2f} MB to {:.2f} MB, in {:.1f} s", Cooked, Models.Num(), UpToDate, static_cast<double>(SourceBytes) / 1048576.0,
                                            static_cast<double>(CookedBytes) / 1048576.0, Milliseconds / 1000.0);
    if (!Failures.IsEmpty())
    {
        return MakeError("{}; {} could not be cooked: {}", Summary, Failures.Num(), FString::Join(Failures, "; "));
    }
    return FCommandResult{.Message = Summary};
}

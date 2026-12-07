#include "Commands/Library/FAssetCommands.h"

#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/Library/FAssetTypes.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"

/** The most references a refused delete lists */
static constexpr int32 MaxListedReferences = 3;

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
        return MakeError("'{}' is not a kind of file that can be imported: give an image (.png), a font (.ttf), data "
                         "(.toml) or input (.input). Scenes and prefabs are made in the editor.",
            FPath::GetFileName(File));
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
    const FString Target = FindFreePath(*Folder, FPath::GetBaseFileName(File), GetDottedExtension(File));
    if (const TResult<void> Copied = FFileSystem::CopyFile(File, Target); Copied.IsError())
    {
        return Copied.GetError();
    }
    const TResult<FAssetId> Id = SaveNewMeta(Target, Type.GetValue());
    if (Id.IsError())
    {
        return Id.GetError();
    }
    NotifyChanged(Context);
    return FCommandResult{.Message = FString::Format("Imported {} as {} {}.", FPath::GetFileName(Target),
                              FAssetTypes::GetName(Type.GetValue()), Id->ToString())};
}

TResult<FCommandResult> FAssetCommands::Rename(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    if (Entry.IsError())
    {
        return Entry.GetError();
    }
    const FString& Name = *Arguments.Find("name");
    if (const TResult<void> Checked = CheckName(Name, "a file"); Checked.IsError())
    {
        return Checked.GetError();
    }

    // A scene's folder takes the new name too
    const FString FileName = FString::Format("{}{}", Name, GetDottedExtension(Entry->SourcePath));
    const FString Directory = FPath::GetDirectory(Entry->SourcePath);
    const FString NewSource = IsFolderAsset(Entry->Type)
        ? FPath::Combine(FPath::Combine(FPath::GetDirectory(Directory), Name), FileName)
        : FPath::Combine(Directory, FileName);
    if (FPath::Normalize(NewSource) == FPath::Normalize(Entry->SourcePath))
    {
        return FCommandResult{.Message = "The asset has that name already."};
    }
    const FString OldPath = GetContentPath(*Entry, *Context.Assets);
    if (const TResult<void> Moved = MoveFiles(*Entry, NewSource); Moved.IsError())
    {
        return Moved.GetError();
    }
    NotifyChanged(Context);
    return FCommandResult{
        .Message = FString::Format("Renamed {} to {}; it keeps its id {}.", OldPath, Name, Entry->Id.ToString())};
}

TResult<FCommandResult> FAssetCommands::Duplicate(
    const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, false);
    if (Entry.IsError())
    {
        return Entry.GetError();
    }
    const TResult<FString> NewSource = CopyBeside(*Entry);
    if (NewSource.IsError())
    {
        return NewSource.GetError();
    }

    // The copy is a new asset, with an id of its own
    const TResult<FAssetId> Id = SaveNewMeta(*NewSource, Entry->Type);
    if (Id.IsError())
    {
        return Id.GetError();
    }
    NotifyChanged(Context);
    return FCommandResult{.Message = FString::Format("Duplicated {} as {}, with the new id {}.",
                              GetContentPath(*Entry, *Context.Assets), FPath::GetFileName(*NewSource), Id->ToString())};
}

TResult<FString> FAssetCommands::CopyBeside(const FAssetEntry& Entry)
{
    const FString Dot = GetDottedExtension(Entry.SourcePath);
    const FString Base = FPath::GetBaseFileName(Entry.SourcePath);
    if (!IsFolderAsset(Entry.Type))
    {
        const FString NewSource = FindFreePath(FPath::GetDirectory(Entry.SourcePath), Base, Dot);
        if (const TResult<void> Copied = FFileSystem::CopyFile(Entry.SourcePath, NewSource); Copied.IsError())
        {
            return Copied.GetError();
        }
        return NewSource;
    }

    // A copy of the whole folder, whose scene file then takes the new name and loses the old .meta
    const FString OldFolder = FPath::GetDirectory(Entry.SourcePath);
    const FString NewFolder = FindFreePath(FPath::GetDirectory(OldFolder), Base, "");
    if (const TResult<void> Copied = CopyDirectory(OldFolder, NewFolder); Copied.IsError())
    {
        return Copied.GetError();
    }
    const FString CopiedSource = FPath::Combine(NewFolder, FPath::GetFileName(Entry.SourcePath));
    const FString NewSource = FPath::Combine(NewFolder, FString::Format("{}{}", FPath::GetFileName(NewFolder), Dot));
    if (const TResult<void> Renamed = FFileSystem::Move(CopiedSource, NewSource); Renamed.IsError())
    {
        return Renamed.GetError();
    }
    if (const TResult<void> Removed = FFileSystem::DeleteFile(FAssetMetaFile::GetMetaPath(CopiedSource));
        Removed.IsError())
    {
        return Removed.GetError();
    }
    return NewSource;
}

TResult<FCommandResult> FAssetCommands::Move(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    if (Entry.IsError())
    {
        return Entry.GetError();
    }
    const TResult<FString> Target = GetFolder(Arguments, Context);
    if (Target.IsError())
    {
        return Target.GetError();
    }
    const FString FileName = FPath::GetFileName(Entry->SourcePath);
    const FString NewSource = IsFolderAsset(Entry->Type)
        ? FPath::Combine(FPath::Combine(*Target, FPath::GetFileName(FPath::GetDirectory(Entry->SourcePath))), FileName)
        : FPath::Combine(*Target, FileName);
    if (FPath::Normalize(NewSource) == FPath::Normalize(Entry->SourcePath))
    {
        return FCommandResult{.Message = "The asset is in that folder already."};
    }
    const FString OldPath = GetContentPath(*Entry, *Context.Assets);
    if (const TResult<void> Moved = MoveFiles(*Entry, NewSource); Moved.IsError())
    {
        return Moved.GetError();
    }
    NotifyChanged(Context);
    const FString* const Given = Arguments.Find("folder");
    const FString Folder = Given != nullptr ? FPath::Normalize(*Given) : FString();
    return FCommandResult{.Message = FString::Format("Moved {} to {}; it keeps its id {}.", OldPath,
                              Folder.IsEmpty() ? FString("Content") : Folder, Entry->Id.ToString())};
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
    const FStringView ReferenceNoun = References.Num() == 1 ? "reference" : "references";
    const FString* const Force = Arguments.Find("force");
    if (!References.IsEmpty() && (Force == nullptr || *Force != "true"))
    {
        TArray<FString> Places;
        for (int32 Index = 0; Index < FMath::Min(References.Num(), MaxListedReferences); ++Index)
        {
            Places.Add(FString::Format("{} ({})", References[Index].Where, References[Index].Field));
        }
        return MakeError("{} {} will break: {}{}. Add --force to delete anyway.", References.Num(), ReferenceNoun,
            FString::Join(Places, ", "), References.Num() > MaxListedReferences ? ", ..." : "");
    }

    // The files go to Saved/Deleted, under the same path, so they can be put back by hand
    const FString Path = GetContentPath(*Entry, *Context.Assets);
    const FString Project = FPath::GetDirectory(FPath::Normalize(Context.Assets->GetContentDirectory()));
    const FString Deleted = FPath::Combine(Project, "Saved/Deleted");
    const FString Scene = FPath::GetDirectory(Path);
    const FString NewSource = IsFolderAsset(Entry->Type)
        ? FPath::Combine(
              FindFreePath(FPath::Combine(Deleted, FPath::GetDirectory(Scene)), FPath::GetFileName(Scene), ""),
              FPath::GetFileName(Entry->SourcePath))
        : FindFreePath(FPath::Combine(Deleted, Scene), FPath::GetBaseFileName(Entry->SourcePath),
              GetDottedExtension(Entry->SourcePath));
    if (const TResult<void> Moved = MoveFiles(*Entry, NewSource); Moved.IsError())
    {
        return Moved.GetError();
    }
    NotifyChanged(Context);
    const FString Broken = References.IsEmpty()
        ? FString()
        : FString::Format(" {} {} now point at nothing.", References.Num(), ReferenceNoun);
    return FCommandResult{.Message = FString::Format("Deleted {}: its files are in Saved/Deleted.{}", Path, Broken)};
}

TResult<FString> FAssetCommands::GetFolder(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const FString* const Given = Arguments.Find("folder");
    const TResult<FString> Folder = CheckFolder(Given != nullptr ? Given->View() : FStringView());
    if (Folder.IsError())
    {
        return Folder.GetError();
    }
    const FString Content(Context.Assets->GetContentDirectory());
    return Folder->IsEmpty() ? Content : FPath::Combine(Content, *Folder);
}

TResult<FAssetEntry> FAssetCommands::GetAsset(
    const MCommandArguments& Arguments, const FAssetCommandContext& Context, bool bNotOpenScene)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no assets.");
    }
    TResult<FAssetEntry> Entry = FindAsset(*Arguments.Find("asset"), *Context.Assets);
    if (Entry.IsOk() && bNotOpenScene && IsOpenScene(*Entry, Context))
    {
        return MakeError(
            "{} is the open scene: open another scene first.", GetContentPath(*Entry, *Context.Assets));
    }
    return Entry;
}

TResult<void> FAssetCommands::MoveFiles(const FAssetEntry& Entry, FStringView NewSource)
{
    if (IsFolderAsset(Entry.Type))
    {
        return MoveFolder(Entry, NewSource);
    }

    // The source file, then its .meta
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

TResult<void> FAssetCommands::MoveFolder(const FAssetEntry& Entry, FStringView NewSource)
{
    // The folder moves, then the scene file and its .meta take the folder's name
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
    for (const FString& File : *Files)
    {
        const FString Target = FPath::Combine(To, FPath::Normalize(File).View().Mid(Root.Len() + 1));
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

TResult<FAssetId> FAssetCommands::SaveNewMeta(FStringView Source, EAssetType Type)
{
    const FAssetMeta Meta{.Id = FAssetId::New(), .Type = Type};
    if (const TResult<void> Saved = FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(Source)); Saved.IsError())
    {
        return Saved.GetError();
    }
    return Meta.Id;
}

FString FAssetCommands::FindFreePath(FStringView Directory, FStringView Base, FStringView Extension)
{
    FString Path = FPath::Combine(Directory, FString::Format("{}{}", Base, Extension));
    for (int32 Number = 2; FFileSystem::Exists(Path) || FFileSystem::Exists(FAssetMetaFile::GetMetaPath(Path));
        ++Number)
    {
        Path = FPath::Combine(Directory, FString::Format("{}_{}{}", Base, Number, Extension));
    }
    return Path;
}

FString FAssetCommands::GetDottedExtension(FStringView Path)
{
    const FString Extension = FPath::GetExtension(Path);
    return Extension.IsEmpty() ? FString() : FString::Format(".{}", Extension);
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

TResult<FString> FAssetCommands::CheckFolder(FStringView Folder)
{
    FString Normalized = FPath::Normalize(Folder);
    if (Normalized.Contains("..") || Normalized.Contains(":") || Normalized.StartsWith("/"))
    {
        return MakeError("'{}' is not a folder in Content: give a path such as Sprites/Ships.", Normalized);
    }
    return Normalized;
}

void FAssetCommands::NotifyChanged(const FAssetCommandContext& Context)
{
    if (Context.OnChanged)
    {
        Context.OnChanged();
    }
}

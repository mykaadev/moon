#include "Commands/Library/FAssetFiles.h"

#include "AssetImport/Library/FCook.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/Library/FAssetTypes.h"
#include "Assets/Library/FCookedFile.h"
#include "Commands/Library/FWorldCommands.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "Toml/FTomlNode.h"

static constexpr FLogCategory LogCook{"Cook"};

/** The bytes in a megabyte, for the cook's summary */
static constexpr double BytesPerMegabyte = 1048576.0;

/** The table that holds an object's components */
static constexpr FStringView ComponentsPrefix = "Components.";

/** The most references a refused delete lists */
static constexpr int32 MaxListedReferences = 3;

bool FAssetFiles::IsOpenScene(const FAssetEntry& Entry, const FAssetCommandContext& Context)
{
    return Entry.Type == EAssetType::Scene && Context.Scene != nullptr && !Context.Scene->IsUntitled()
        && FPath::Normalize(Context.Scene->GetSceneFile()) == FPath::Normalize(Entry.SourcePath);
}

TArray<FAssetFiles::FTextReference> FAssetFiles::FindInText(FStringView Text, FStringView IdText)
{
    TArray<FTextReference> Found;
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text);
    if (Root.IsError())
    {
        // A file that cannot be parsed still counts when the id appears in it, so nothing it names is missed
        if (Text.Contains(IdText, ECaseSensitivity::Insensitive))
        {
            Found.Add({.ObjectName = {}, .Field = "a file that is not valid TOML"});
        }
        return Found;
    }

    // A component's fields are named from the component on, as "Sprite.Texture"
    const FString ObjectName = (*Root)["Object"]["Name"].GetString().Get(FString());
    TArray<FString> Fields;
    FindInNode(*Root, FString(), IdText, Fields);
    for (const FString& Field : Fields)
    {
        Found.Add({ObjectName,
            Field.StartsWith(ComponentsPrefix) ? FString(Field.View().Mid(ComponentsPrefix.Len())) : Field});
    }
    return Found;
}

void FAssetFiles::FindInNode(
    const FTomlNode& Node, const FString& Field, FStringView IdText, TArray<FString>& OutFields)
{
    if (Node.IsTable())
    {
        for (const FString& Key : Node.GetKeys())
        {
            FindInNode(Node[Key], Field.IsEmpty() ? Key : FString::Format("{}.{}", Field, Key), IdText, OutFields);
        }
        return;
    }
    if (Node.IsArray())
    {
        for (const FTomlNode& Item : Node.GetItems())
        {
            FindInNode(Item, Field, IdText, OutFields);
        }
        return;
    }
    const TOptional<FString> Value = Node.GetString();
    if (Value.IsSet() && Value.GetValue().Contains(IdText, ECaseSensitivity::Insensitive))
    {
        OutFields.AddUnique(Field);
    }
}

TArray<FString> FAssetFiles::ReadTexts(const FAssetEntry& Entry, const FAssetCommandContext& Context)
{
    // The open scene as it is now, with its unsaved changes; any other scene from its files
    TArray<FString> Texts;
    if (IsOpenScene(Entry, Context) && Context.Types != nullptr)
    {
        for (const MEntity Entity : FScene::GetObjectEntities(Context.Scene->GetWorld()))
        {
            Texts.Add(FScene::WriteObject(Entity, *Context.Types, Context.Scene->GetPrefabs()));
        }
    }
    else if (FAssetCommands::IsFolderAsset(Entry.Type))
    {
        if (TResult<TArray<FString>> Read = FScene::ReadObjectFiles(Entry.SourcePath); Read.IsOk())
        {
            Texts = Read.StealValue();
        }
    }
    else if (Entry.Type == EAssetType::Data || Entry.Type == EAssetType::InputActions)
    {
        if (TResult<FString> Text = FFileSystem::ReadTextFile(Entry.SourcePath); Text.IsOk())
        {
            Texts.Add(Text.StealValue());
        }
    }
    return Texts;
}

TResult<FCommandResult> FAssetFiles::Cook(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<TArray<FString>> Models = GetModelsToCook(Arguments, Context);
    if (Models.IsError())
    {
        return Models.GetError();
    }

    // A model that cannot be cooked does not stop the others; every failure is reported at the end
    MJobSystem Jobs(MJobSystem::GetDefaultWorkerCount());
    const FString Directory = FCookedFile::GetDirectory(Context.Assets->GetContentDirectory());
    TArray<FString> Failures;
    int32 Cooked = 0;
    int64 SourceBytes = 0;
    int64 CookedBytes = 0;
    double Milliseconds = 0.0;
    for (const FString& Model : *Models)
    {
        const TResult<FCook::FReport> Report = FCook::CookModel(Model, Directory, Jobs);
        if (Report.IsError())
        {
            Failures.Add(FString::Format("{}: {}", FPath::GetFileName(Model), Report.GetError().Message));
            continue;
        }
        FLog::Info(LogCook, "{}", FCook::Describe(*Report));
        Cooked += Report->bUpToDate ? 0 : 1;
        SourceBytes += Report->bUpToDate ? 0 : Report->SourceBytes;
        CookedBytes += Report->CookedBytes;
        Milliseconds += Report->Milliseconds;
    }
    const int32 UpToDate = Models->Num() - Cooked - Failures.Num();
    const FString Summary = FString::Format(
        "Cooked {} of {} models ({} up to date), {:.2f} MB to {:.2f} MB, in {:.1f} s", Cooked, Models->Num(), UpToDate,
        static_cast<double>(SourceBytes) / BytesPerMegabyte, static_cast<double>(CookedBytes) / BytesPerMegabyte,
        Milliseconds / 1000.0);
    if (!Failures.IsEmpty())
    {
        return MakeError("{}; {} could not be cooked: {}", Summary, Failures.Num(), FString::Join(Failures, "; "));
    }
    return FCommandResult{.Message = Summary};
}

TResult<TArray<FString>> FAssetFiles::GetModelsToCook(
    const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("There is no project, so there is nothing to cook.");
    }
    TArray<FString> Models;
    if (const FString* const Asset = Arguments.Find("asset"); Asset != nullptr && !Asset->IsEmpty())
    {
        const TResult<FAssetEntry> Entry = FAssetCommands::FindAsset(*Asset, *Context.Assets);
        if (Entry.IsError())
        {
            return Entry.GetError();
        }
        if (Entry->Type != EAssetType::Mesh || !FCookedFile::CanCook(Entry->SourcePath))
        {
            return MakeError("'{}' is not a .glb model, and only those are cooked.", *Asset);
        }
        Models.Add(Entry->SourcePath);
        return Models;
    }
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (Entry.Type == EAssetType::Mesh && FCookedFile::CanCook(Entry.SourcePath))
        {
            Models.Add(Entry.SourcePath);
        }
    }
    return Models;
}

TResult<FCommandResult> FAssetFiles::Import(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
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
    if (!Type.IsSet() || FAssetCommands::IsFolderAsset(Type.GetValue()))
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
    const FString Target = FindFreePath(*Folder, FPath::GetBaseFileName(File), FPath::GetDottedExtension(File));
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

TResult<FCommandResult> FAssetFiles::Rename(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    if (Entry.IsError())
    {
        return Entry.GetError();
    }
    const FString& Name = *Arguments.Find("name");
    if (const TResult<void> Checked = FAssetCommands::CheckName(Name, "a file"); Checked.IsError())
    {
        return Checked.GetError();
    }

    // A scene's folder takes the new name too
    const FString FileName = FString::Format("{}{}", Name, FPath::GetDottedExtension(Entry->SourcePath));
    const FString Directory = FPath::GetDirectory(Entry->SourcePath);
    const FString NewSource = FAssetCommands::IsFolderAsset(Entry->Type)
        ? FPath::Combine(FPath::Combine(FPath::GetDirectory(Directory), Name), FileName)
        : FPath::Combine(Directory, FileName);
    if (FPath::Normalize(NewSource) == FPath::Normalize(Entry->SourcePath))
    {
        return FCommandResult{.Message = "The asset has that name already."};
    }
    const FString OldPath = FAssetCommands::GetContentPath(*Entry, *Context.Assets);
    if (const TResult<void> Moved = MoveFiles(*Entry, NewSource); Moved.IsError())
    {
        return Moved.GetError();
    }
    NotifyChanged(Context);
    return FCommandResult{
        .Message = FString::Format("Renamed {} to {}; it keeps its id {}.", OldPath, Name, Entry->Id.ToString())};
}

TResult<FCommandResult> FAssetFiles::Duplicate(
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
    const FString Message = FString::Format("Duplicated {} as {}, with the new id {}.",
        FAssetCommands::GetContentPath(*Entry, *Context.Assets), FPath::GetFileName(*NewSource), Id->ToString());
    return FCommandResult{.Message = Message};
}

TResult<FString> FAssetFiles::CopyBeside(const FAssetEntry& Entry)
{
    const FString Dot = FPath::GetDottedExtension(Entry.SourcePath);
    const FString Base = FPath::GetBaseFileName(Entry.SourcePath);
    if (!FAssetCommands::IsFolderAsset(Entry.Type))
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
    if (const TResult<void> Copied = FFileSystem::CopyDirectory(OldFolder, NewFolder); Copied.IsError())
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

TResult<FCommandResult> FAssetFiles::Move(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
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
    const FString NewSource = FAssetCommands::IsFolderAsset(Entry->Type)
        ? FPath::Combine(FPath::Combine(*Target, FPath::GetFileName(FPath::GetDirectory(Entry->SourcePath))), FileName)
        : FPath::Combine(*Target, FileName);
    if (FPath::Normalize(NewSource) == FPath::Normalize(Entry->SourcePath))
    {
        return FCommandResult{.Message = "The asset is in that folder already."};
    }
    const FString OldPath = FAssetCommands::GetContentPath(*Entry, *Context.Assets);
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

TResult<FCommandResult> FAssetFiles::Delete(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    if (Entry.IsError())
    {
        return Entry.GetError();
    }

    // Something that still points at the asset would break, so it takes --force
    const TArray<FAssetReference> References = FAssetCommands::FindReferences(Entry->Id, Context);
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
    const FString Path = FAssetCommands::GetContentPath(*Entry, *Context.Assets);
    const FString Project = FPath::GetDirectory(FPath::Normalize(Context.Assets->GetContentDirectory()));
    const FString Deleted = FPath::Combine(Project, "Saved/Deleted");
    const FString Scene = FPath::GetDirectory(Path);
    const FString NewSource = FAssetCommands::IsFolderAsset(Entry->Type)
        ? FPath::Combine(
              FindFreePath(FPath::Combine(Deleted, FPath::GetDirectory(Scene)), FPath::GetFileName(Scene), ""),
              FPath::GetFileName(Entry->SourcePath))
        : FindFreePath(FPath::Combine(Deleted, Scene), FPath::GetBaseFileName(Entry->SourcePath),
              FPath::GetDottedExtension(Entry->SourcePath));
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

TResult<FString> FAssetFiles::GetFolder(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const FString* const Given = Arguments.Find("folder");
    const TResult<FString> Folder = FAssetCommands::CheckFolder(Given != nullptr ? Given->View() : FStringView());
    if (Folder.IsError())
    {
        return Folder.GetError();
    }
    const FString Content(Context.Assets->GetContentDirectory());
    return Folder->IsEmpty() ? Content : FPath::Combine(Content, *Folder);
}

TResult<FAssetEntry> FAssetFiles::GetAsset(
    const MCommandArguments& Arguments, const FAssetCommandContext& Context, bool bNotOpenScene)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no assets.");
    }
    TResult<FAssetEntry> Entry = FAssetCommands::FindAsset(*Arguments.Find("asset"), *Context.Assets);
    if (Entry.IsOk() && bNotOpenScene && IsOpenScene(*Entry, Context))
    {
        return MakeError(
            "{} is the open scene: open another scene first.", FAssetCommands::GetContentPath(*Entry, *Context.Assets));
    }
    return Entry;
}

TResult<void> FAssetFiles::MoveFiles(const FAssetEntry& Entry, FStringView NewSource)
{
    if (FAssetCommands::IsFolderAsset(Entry.Type))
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

TResult<void> FAssetFiles::MoveFolder(const FAssetEntry& Entry, FStringView NewSource)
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

TResult<FAssetId> FAssetFiles::SaveNewMeta(FStringView Source, EAssetType Type)
{
    const FAssetMeta Meta{.Id = FAssetId::New(), .Type = Type};
    if (const TResult<void> Saved = FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(Source)); Saved.IsError())
    {
        return Saved.GetError();
    }
    return Meta.Id;
}

FString FAssetFiles::FindFreePath(FStringView Directory, FStringView Base, FStringView Extension)
{
    const auto GetPath = [&](FStringView Name)
    {
        return FPath::Combine(Directory, FString::Format("{}{}", Name, Extension));
    };
    const FString Name = FWorldCommands::FindFreeName(Base, '_',
        [&](FStringView Candidate)
    {
        const FString Path = GetPath(Candidate);
        return FFileSystem::Exists(Path) || FFileSystem::Exists(FAssetMetaFile::GetMetaPath(Path));
    });
    return GetPath(Name);
}

void FAssetFiles::NotifyChanged(const FAssetCommandContext& Context)
{
    if (Context.OnChanged)
    {
        Context.OnChanged();
    }
}

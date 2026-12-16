#include "Commands/Library/FAssetFiles.h"

#include "AssetImport/Library/FCook.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/Library/FCookedFile.h"
#include "Assets/MAssetTypes.h"
#include "Commands/Library/FWorldCommands.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "Toml/FTomlNode.h"
#include "World/FWorldAssetTypes.h"

static constexpr FLogCategory LogCook{"Cook"};

/** The bytes in a megabyte, for the cook's summary */
static constexpr double BytesPerMegabyte = 1048576.0;

/** The table that holds an object's components */
static constexpr FStringView ComponentsPrefix = "Components.";

/** The most references a refused delete lists */
static constexpr int32 MaxListedReferences = 3;

bool FAssetFiles::IsOpenScene(const FAssetEntry& Entry, const FAssetCommandContext& Context)
{
    return Entry.Type == FWorldAssetTypes::Scene && Context.Scene != nullptr && !Context.Scene->IsUntitled()
        && FPath::Normalize(Context.Scene->GetSceneFile()) == FPath::Normalize(Entry.SourcePath);
}

TArray<FAssetFiles::FTextReference> FAssetFiles::FindInText(FStringView Text, FStringView IdText, bool bObjectFile)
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
    FindInNode(*Root, FString(), IdText, bObjectFile, Fields);
    for (const FString& Field : Fields)
    {
        Found.Add({ObjectName,
            Field.StartsWith(ComponentsPrefix) ? FString(Field.View().Mid(ComponentsPrefix.Len())) : Field});
    }
    return Found;
}

void FAssetFiles::FindInNode(
    const FTomlNode& Node, const FString& Field, FStringView IdText, bool bObjectFile, TArray<FString>& OutFields)
{
    if (bObjectFile && Field == "Object.Name")
    {
        return;
    }
    if (Node.IsTable())
    {
        for (const FString& Key : Node.GetKeys())
        {
            FindInNode(Node[Key], Field.IsEmpty() ? Key : FString::Format("{}.{}", Field, Key), IdText, bObjectFile, OutFields);
        }
        return;
    }
    if (Node.IsArray())
    {
        for (const FTomlNode& Item : Node.GetItems())
        {
            FindInNode(Item, Field, IdText, bObjectFile, OutFields);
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
    // An open scene or prefab is read from its document, including unsaved changes.
    TArray<FString> Texts;
    const MSceneDocument* Open = nullptr;
    const auto Matches = [&Entry](const MSceneDocument* Document)
    {
        return Document != nullptr && !Document->IsUntitled()
            && FPath::Normalize(Document->GetSceneFile()) == FPath::Normalize(Entry.SourcePath);
    };
    if (Context.GetDocuments)
    {
        for (const MSceneDocument* Document : Context.GetDocuments())
        {
            if (Matches(Document))
            {
                Open = Document;
                break;
            }
        }
    }
    if (Open == nullptr && Matches(Context.Scene))
    {
        Open = Context.Scene;
    }
    if (Open != nullptr)
    {
        for (const MEntity Entity : FScene::GetObjectEntities(Open->GetWorld()))
        {
            Texts.Add(FScene::WriteObject(Entity, Open->GetTypes(), Open->GetPrefabs()));
        }
    }
    else if (Context.Assets->IsFolderAsset(Entry.Type))
    {
        if (TResult<TArray<FString>> Read = FScene::ReadObjectFiles(Entry.SourcePath); Read.IsOk())
        {
            Texts = Read.StealValue();
        }
    }
    else if (const FAssetTypeDesc* const Type = Context.Assets->GetAssetTypes().FindDesc(Entry.Type); Type != nullptr && Type->bTextReferences)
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
    ENGINE_RETURN_IF_ERROR(Models);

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
            Failures.Add(FString::Format("{}: {}", FPath::GetBaseFileName(Model), Report.GetError().Message));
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
    if (const FString* const Asset = Arguments.FindArgument("asset"); Asset != nullptr && !Asset->IsEmpty())
    {
        const TResult<FAssetEntry> Entry = Context.Assets->Resolve(*Asset);
        ENGINE_RETURN_IF_ERROR(Entry);
        if (Entry->Type != FAssetsAssetTypes::Mesh || !FCookedFile::CanCook(Entry->SourcePath))
        {
            return MakeError("'{}' is not a .glb model, and only those are cooked.", *Asset);
        }
        Models.Add(Entry->SourcePath);
        return Models;
    }
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (Entry.Type == FAssetsAssetTypes::Mesh && FCookedFile::CanCook(Entry.SourcePath))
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
    const FString& File = *Arguments.FindArgument("file");
    if (!FFileSystem::IsFile(File))
    {
        return MakeError("There is no file at '{}'.", File);
    }
    const FAssetTypeDesc* const Type = Context.Assets->GetAssetTypes().FindByExtension(FPath::GetExtension(File));
    if (Type == nullptr || Type->bFolderAsset)
    {
        return MakeError("'{}' is not a type of file that can be imported: give an image (.png), a font (.ttf), data "
                         "(.toml) or input (.input). Scenes and prefabs are made in the editor.",
            FPath::GetFileName(File));
    }
    const TResult<FString> Folder = GetFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(*Folder));
    const FString Target = FindFreePath(*Folder, FPath::GetBaseFileName(File), FPath::GetDottedExtension(File));
    ENGINE_RETURN_IF_ERROR(FFileSystem::CopyFile(File, Target));
    const TResult<FAssetId> Id = SaveNewMeta(Target, Type->Name);
    ENGINE_RETURN_IF_ERROR(Id);
    NotifyChanged(Context);
    return FCommandResult{.Message = FString::Format("Imported {} ({}).", FPath::GetBaseFileName(Target),
                              Type->Name.GetText()),
        .Asset = Id.GetValue().Guid};
}

TResult<FCommandResult> FAssetFiles::Create(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no content folder.");
    }
    const FString& Name = *Arguments.FindArgument("name");
    ENGINE_RETURN_IF_ERROR(FAssetCommands::CheckName(Name, "a file"));
    const FString* const Text = Arguments.FindArgument("text");
    const FStringView Contents = Text != nullptr ? Text->View() : FStringView();
    if (const TResult<FTomlNode> Parsed = FTomlNode::Parse(Contents, Name); Parsed.IsError())
    {
        return MakeError("The text is not TOML: {}", Parsed.GetError().Message);
    }
    const TResult<FString> Folder = GetFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(*Folder));
    const FString Target = FindFreePath(*Folder, Name, ".toml");
    ENGINE_RETURN_IF_ERROR(FFileSystem::WriteTextFile(Target, Contents));
    // A file without its meta would be an asset with no id, so it goes when the meta cannot be saved
    const TResult<FAssetId> Id = SaveNewMeta(Target, FAssetsAssetTypes::Data);
    if (Id.IsError())
    {
        (void)FFileSystem::DeleteFile(Target);
        return Id.GetError();
    }
    NotifyChanged(Context);
    return FCommandResult{.Message = FString::Format("Created {}.", FPath::GetBaseFileName(Target)),
        .Asset = Id.GetValue().Guid};
}

TResult<FCommandResult> FAssetFiles::Rename(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    ENGINE_RETURN_IF_ERROR(Entry);
    const FString& Name = *Arguments.FindArgument("name");
    ENGINE_RETURN_IF_ERROR(FAssetCommands::CheckName(Name, "a file"));

    // A scene's folder takes the new name too
    const FString FileName = FString::Format("{}{}", Name, FPath::GetDottedExtension(Entry->SourcePath));
    const FString Directory = FPath::GetDirectory(Entry->SourcePath);
    const FString NewSource = Context.Assets->IsFolderAsset(Entry->Type)
        ? FPath::Combine(FPath::Combine(FPath::GetDirectory(Directory), Name), FileName)
        : FPath::Combine(Directory, FileName);
    if (FPath::Normalize(NewSource) == FPath::Normalize(Entry->SourcePath))
    {
        return FCommandResult{.Message = "The asset has that name already."};
    }
    ENGINE_RETURN_IF_ERROR(MoveFiles(*Entry, NewSource, Context));
    NotifyChanged(Context);
    return FCommandResult{.Message = FString::Format("Renamed {} to {}.", MAssetRegistry::GetDisplayName(*Entry), Name)};
}

TResult<FCommandResult> FAssetFiles::Duplicate(
    const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, false);
    ENGINE_RETURN_IF_ERROR(Entry);
    // The copy is a new asset, with an id of its own and the original's import settings. The
    // .meta file is read first, so a failure leaves no copied file behind
    const TResult<FAssetMeta> Original = FAssetMetaFile::Load(FAssetMetaFile::GetMetaPath(Entry->SourcePath));
    ENGINE_RETURN_IF_ERROR(Original);
    const TResult<FString> NewSource = CopyFiles(*Entry, Context);
    ENGINE_RETURN_IF_ERROR(NewSource);
    FAssetMeta Copy = Original.GetValue();
    Copy.Id = FAssetId::New();
    ENGINE_RETURN_IF_ERROR(FAssetMetaFile::Save(Copy, FAssetMetaFile::GetMetaPath(*NewSource)));
    NotifyChanged(Context);
    const FString Message = FString::Format(
        "Duplicated {} as {}.", MAssetRegistry::GetDisplayName(*Entry), FPath::GetBaseFileName(*NewSource));
    return FCommandResult{.Message = Message, .Asset = Copy.Id.Guid};
}

TResult<FString> FAssetFiles::CopyFiles(const FAssetEntry& Entry, const FAssetCommandContext& Context)
{
    const FString Dot = FPath::GetDottedExtension(Entry.SourcePath);
    const FString Base = FPath::GetBaseFileName(Entry.SourcePath);

    // Beside the original, which for a module's asset is the same folder in the project
    const FString Directory =
        FPath::Combine(Context.Assets->GetContentDirectory(), FPath::GetDirectory(Context.Assets->GetContentPath(Entry)));
    if (!Context.Assets->IsFolderAsset(Entry.Type))
    {
        ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(Directory));
        const FString NewSource = FindFreePath(Directory, Base, Dot);
        ENGINE_RETURN_IF_ERROR(FFileSystem::CopyFile(Entry.SourcePath, NewSource));
        return NewSource;
    }

    // A copy of the whole folder, whose scene file then takes the new name and loses the old .meta
    ENGINE_RETURN_IF_ERROR(CheckFolderCopy(Entry));
    const FString OldFolder = FPath::GetDirectory(Entry.SourcePath);
    const FString NewFolder = FindFreePath(FPath::GetDirectory(Directory), Base, "");
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(NewFolder)));
    ENGINE_RETURN_IF_ERROR(FFileSystem::CopyDirectory(OldFolder, NewFolder));
    const FString CopiedSource = FPath::Combine(NewFolder, FPath::GetFileName(Entry.SourcePath));
    const FString NewSource = FPath::Combine(NewFolder, FString::Format("{}{}", FPath::GetFileName(NewFolder), Dot));
    if (NewSource != CopiedSource)
    {
        ENGINE_RETURN_IF_ERROR(FFileSystem::Move(CopiedSource, NewSource));
    }
    ENGINE_RETURN_IF_ERROR(FFileSystem::DeleteFile(FAssetMetaFile::GetMetaPath(CopiedSource)));
    return NewSource;
}

TResult<void> FAssetFiles::CheckFolderCopy(const FAssetEntry& Entry)
{
    const FString Folder = FPath::Normalize(FPath::GetDirectory(Entry.SourcePath));
    const FString OwnMeta = FPath::Normalize(FAssetMetaFile::GetMetaPath(Entry.SourcePath));
    const TResult<TArray<FString>> Files = FFileSystem::ListFiles(Folder, true);
    ENGINE_RETURN_IF_ERROR(Files);
    for (const FString& File : *Files)
    {
        const FString Path = FPath::Normalize(File);
        if (!Path.EndsWith(".meta") || Path == OwnMeta)
        {
            continue;
        }
        const FString Name = Path.Mid(Folder.Len() + 1);
        return MakeError("{} cannot be duplicated: its folder also holds the asset {}, and two copies of an asset "
                         "cannot have the same id. Move that asset out of the folder first.",
            MAssetRegistry::GetDisplayName(Entry), Name.Left(Name.Len() - FStringView(".meta").Len()));
    }
    return {};
}

TResult<FCommandResult> FAssetFiles::Move(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    ENGINE_RETURN_IF_ERROR(Entry);
    const TResult<FString> Target = GetFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Target);
    const FString FileName = FPath::GetFileName(Entry->SourcePath);
    const FString NewSource = Context.Assets->IsFolderAsset(Entry->Type)
        ? FPath::Combine(FPath::Combine(*Target, FPath::GetFileName(FPath::GetDirectory(Entry->SourcePath))), FileName)
        : FPath::Combine(*Target, FileName);
    if (FPath::Normalize(NewSource) == FPath::Normalize(Entry->SourcePath))
    {
        return FCommandResult{.Message = "The asset is in that folder already."};
    }
    ENGINE_RETURN_IF_ERROR(MoveFiles(*Entry, NewSource, Context));
    NotifyChanged(Context);
    const FString* const Given = Arguments.FindArgument("folder");
    const FString Folder = *FAssetCommands::CheckFolder(Given != nullptr ? Given->View() : FStringView(), *Context.Assets);
    return FCommandResult{.Message = FString::Format("Moved {} to {}.", MAssetRegistry::GetDisplayName(*Entry),
                              Folder.IsEmpty() ? FString("Content") : Folder)};
}

TResult<FCommandResult> FAssetFiles::Delete(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    ENGINE_RETURN_IF_ERROR(Entry);

    // Something that still points at the asset would break, so it takes --force
    const TArray<FAssetReference> References = FAssetCommands::FindReferences(Entry->Id, Context);
    const FStringView ReferenceNoun = References.Num() == 1 ? "reference" : "references";
    const FString* const Force = Arguments.FindArgument("force");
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
    const FString Path = Context.Assets->GetContentPath(*Entry);
    const FString Project = FPath::GetDirectory(FPath::Normalize(Context.Assets->GetContentDirectory()));
    const FString Deleted = FPath::Combine(Project, "Saved/Deleted");
    const FString Scene = FPath::GetDirectory(Path);
    const FString NewSource = Context.Assets->IsFolderAsset(Entry->Type)
        ? FPath::Combine(
              FindFreePath(FPath::Combine(Deleted, FPath::GetDirectory(Scene)), FPath::GetFileName(Scene), ""),
              FPath::GetFileName(Entry->SourcePath))
        : FindFreePath(FPath::Combine(Deleted, Scene), FPath::GetBaseFileName(Entry->SourcePath),
              FPath::GetDottedExtension(Entry->SourcePath));
    ENGINE_RETURN_IF_ERROR(MoveFiles(*Entry, NewSource, Context));
    NotifyChanged(Context);
    const FString Broken = References.IsEmpty()
        ? FString()
        : FString::Format(" {} {} now point at nothing.", References.Num(), ReferenceNoun);
    return FCommandResult{.Message = FString::Format(
                              "Deleted {}: its files are in Saved/Deleted.{}", MAssetRegistry::GetDisplayName(*Entry), Broken)};
}

TResult<FString> FAssetFiles::GetFolder(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    const FString* const Given = Arguments.FindArgument("folder");
    const TResult<FString> Folder = FAssetCommands::CheckFolder(Given != nullptr ? Given->View() : FStringView(), *Context.Assets);
    ENGINE_RETURN_IF_ERROR(Folder);
    const FString Content(Context.Assets->GetContentDirectory());
    return Folder->IsEmpty() ? Content : FPath::Combine(Content, *Folder);
}

TResult<FAssetEntry> FAssetFiles::GetAsset(
    const MCommandArguments& Arguments, const FAssetCommandContext& Context, bool bChanges)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no assets.");
    }
    TResult<FAssetEntry> Entry = Context.Assets->Resolve(*Arguments.FindArgument("asset"));
    if (Entry.IsError() || !bChanges)
    {
        return Entry;
    }
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
    if (IsOpenScene(*Entry, Context))
    {
        return MakeError("{} is the open scene: open another scene first.", MAssetRegistry::GetDisplayName(*Entry));
    }
    return Entry;
}

TResult<void> FAssetFiles::MoveFiles(
    const FAssetEntry& Entry, FStringView NewSource, const FAssetCommandContext& Context)
{
    if (Context.Assets->IsFolderAsset(Entry.Type))
    {
        return MoveFolder(Entry, NewSource);
    }

    // The source file, then its .meta
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(NewSource)));
    if (FFileSystem::Exists(NewSource) || FFileSystem::Exists(FAssetMetaFile::GetMetaPath(NewSource)))
    {
        return MakeError("'{}' exists already.", NewSource);
    }
    ENGINE_RETURN_IF_ERROR(FFileSystem::Move(Entry.SourcePath, NewSource));
    return FFileSystem::Move(FAssetMetaFile::GetMetaPath(Entry.SourcePath), FAssetMetaFile::GetMetaPath(NewSource));
}

TResult<void> FAssetFiles::MoveFolder(const FAssetEntry& Entry, FStringView NewSource)
{
    // The folder moves, then the scene file and its .meta take the folder's name
    const FString OldFolder = FPath::GetDirectory(Entry.SourcePath);
    const FString NewFolder = FPath::GetDirectory(NewSource);
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(FPath::GetDirectory(NewFolder)));
    ENGINE_RETURN_IF_ERROR(FFileSystem::Move(OldFolder, NewFolder));
    const FString MovedSource = FPath::Combine(NewFolder, FPath::GetFileName(Entry.SourcePath));
    if (MovedSource == NewSource)
    {
        return {};
    }
    ENGINE_RETURN_IF_ERROR(FFileSystem::Move(MovedSource, NewSource));
    return FFileSystem::Move(FAssetMetaFile::GetMetaPath(MovedSource), FAssetMetaFile::GetMetaPath(NewSource));
}

TResult<FAssetId> FAssetFiles::SaveNewMeta(FStringView Source, FName Type)
{
    const FAssetMeta Meta{.Id = FAssetId::New(), .Type = FString(Type.GetText())};
    ENGINE_RETURN_IF_ERROR(FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(Source)));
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

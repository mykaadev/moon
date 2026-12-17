#include "Commands/Library/FAssetFiles.h"

#include "AssetImport/Library/FCook.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetMetaFile.h"
#include "Assets/Library/FCookedFile.h"
#include "Assets/MAssetTypes.h"
#include "Commands/Library/FAssetChangeFile.h"
#include "Commands/Library/FAssetMoves.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "Reflection/Library/FPropertyText.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "Toml/FTomlNode.h"
#include "World/FWorldAssetTypes.h"

static constexpr FLogCategory LogCook = FLogCategory("Cook");

/** The bytes in a megabyte, for the cook's summary */
static constexpr double BytesPerMegabyte = 1048576.0;

/** The table that holds an object's components */
static constexpr FStringView ComponentsPrefix = "Components.";

/** The most references a refused delete lists */
static constexpr int32 MaxListedReferences = 3;

const MSceneDocument* FAssetFiles::FindOpenScene(const FAuthoringCommandContext& Context)
{
    return Context.GetScene ? &Context.GetScene() : nullptr;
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
            FTextReference WholeFile;
            WholeFile.Field = "a file that is not valid TOML";
            Found.Add(MoveTemp(WholeFile));
        }
        return Found;
    }

    // A component's fields are named from the component on, as "Sprite.Texture"
    const FString ObjectName = (*Root)["Object"]["Name"].GetString().Get(FString());
    TArray<FString> Fields;
    FindInNode(*Root, FString(), IdText, bObjectFile, Fields);
    for (const FString& Field : Fields)
    {
        Found.Add(FTextReference(ObjectName,
            Field.StartsWith(ComponentsPrefix) ? FString(Field.View().Mid(ComponentsPrefix.Len())) : Field));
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

TArray<FString> FAssetFiles::ReadTexts(const FAssetEntry& Entry, const FAuthoringCommandContext& Context)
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
    if (const MSceneDocument* const Scene = FindOpenScene(Context); Open == nullptr && Matches(Scene))
    {
        Open = Scene;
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

TResult<FCommandResult> FAssetFiles::Cook(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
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
    return FCommandResult(Summary);
}

TResult<TArray<FString>> FAssetFiles::GetModelsToCook(
    const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("There is no project, so there is nothing to cook.");
    }
    TArray<FString> Models;
    if (const FString Asset = Arguments.GetArgumentOr("asset", ""); !Asset.IsEmpty())
    {
        const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Asset);
        ENGINE_RETURN_IF_ERROR(Entry);
        if (Entry->Type != FAssetsAssetTypes::Mesh || !FCookedFile::CanCook(Entry->SourcePath))
        {
            return MakeError("'{}' is not a .glb model, and only those are cooked.", Asset);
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

TResult<FCommandResult> FAssetFiles::Import(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<TArray<FAssetImport>> Files = PlanImport(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Files);
    const TResult<FString> Folder = GetFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(*Folder));

    // All of them or none, as one step to undo
    TArray<FAssetMove> Moves;
    FAssetId Last;
    int32 Replaced = 0;
    for (const FAssetImport& File : *Files)
    {
        const TResult<FAssetId> Id = ImportOne(File, *Folder, Context, Moves);
        if (Id.IsError())
        {
            return FAssetMoves::Fail(Id.GetError(), Context);
        }
        Last = *Id;
        Replaced += File.Replaced.IsSet() ? 1 : 0;
    }
    const FString Name = FPath::GetBaseFileName(Moves.Last().After);
    const int32 New = Files->Num() - Replaced;
    const FString What = Files->Num() == 1 ? Name : FString::FormatCount(Files->Num(), "file", "files");
    const FString Label = FString::Format("{} {}", New == 0 ? "Replace" : "Import", What);
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Finish(Label, MoveTemp(Moves), Last, Context));
    FCommandResult Imported(Replaced == 0 || New == 0 ? FString::Format("{} {}.", New == 0 ? "Replaced" : "Imported", What)
                                                      : FString::Format("Imported {} and replaced {}.", New, Replaced));
    Imported.Asset = Last.Guid;
    return Imported;
}

TResult<TArray<FAssetImport>> FAssetFiles::PlanImport(
    const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no content folder.");
    }
    const TResult<FString> Folder = GetFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    TArray<FAssetImport> Imports;
    const TArray<FString> Sources = Arguments.GetArgument("file").Split("|", true);
    if (Sources.IsEmpty())
    {
        return MakeError("Name a file to import.");
    }
    for (const FString& Source : Sources)
    {
        FAssetImport File;
        File.Source = FPath::Normalize(Source);
        if (FFileSystem::IsDirectory(File.Source))
        {
            return MakeError("'{}' is a folder: give the files in it.", FPath::GetFileName(File.Source));
        }
        if (!FFileSystem::IsFile(File.Source))
        {
            return MakeError("There is no file at '{}'.", File.Source);
        }
        File.Type = Context.Assets->GetAssetTypes().FindByExtension(FPath::GetExtension(File.Source));
        if (File.Type == nullptr || File.Type->bFolderAsset)
        {
            const TArray<FString> Known = Context.Assets->GetAssetTypes().GetFileExtensions();
            return MakeError("'{}' is not a type of file that can be imported. These are: {}.",
                FPath::GetFileName(File.Source), FString::Join(Known, ", "));
        }

        // The asset it takes the place of: the one named, or the one of that name in the folder
        if (Arguments.FindArgument("asset") != nullptr)
        {
            TResult<FAssetEntry> Named = GetAsset(Arguments, Context, true);
            ENGINE_RETURN_IF_ERROR(Named);
            if (Named->Type != File.Type->Name || Sources.Num() > 1)
            {
                return MakeError("{} takes one file of its own type, {}.", MAssetRegistry::GetDisplayName(*Named),
                    Context.Assets->GetLabel(Named->Type));
            }
            File.Replaced = Named.StealValue();
        }
        else if (Arguments.IsOn("replace"))
        {
            File.Replaced = FindNamed(FPath::Combine(*Folder, FPath::GetFileName(File.Source)), File.Type->Name, Context);
        }
        if (File.Replaced.IsSet()
            && FPath::Normalize(File.Replaced->SourcePath).Equals(File.Source, ECaseSensitivity::Insensitive))
        {
            return MakeError("{} is that file already. Its changes show by themselves.",
                MAssetRegistry::GetDisplayName(*File.Replaced));
        }

        // Every new one of a type is imported alike, so its settings are looked up once
        const FAssetImport* const Same = Imports.FindByPredicate([&File](const FAssetImport& Other)
        {
            return Other.Type == File.Type && !Other.Replaced.IsSet() && !File.Replaced.IsSet();
        });
        TResult<FAssetMeta> Meta =
            Same != nullptr ? TResult<FAssetMeta>(Same->Meta) : GetImportMeta(File.Replaced, File.Type->Name, *Folder, Context);
        ENGINE_RETURN_IF_ERROR(Meta);
        File.Meta = Meta.StealValue();
        Imports.Add(MoveTemp(File));
    }
    if (const FString* const Settings = Arguments.FindArgument("settings"))
    {
        ENGINE_RETURN_IF_ERROR(SetImport(Imports, *Settings));
    }
    return Imports;
}

TResult<FAssetMeta> FAssetFiles::GetImportMeta(const TOptional<FAssetEntry>& Replaced, FName Type, FStringView Folder,
    const FAuthoringCommandContext& Context)
{
    if (Replaced.IsSet())
    {
        return FAssetMetaFile::Load(FAssetMetaFile::GetMetaPath(Replaced->SourcePath));
    }
    FAssetMeta Meta = FindAlike(Folder, Type, Context);
    Meta.Id = FAssetId();
    Meta.Type = FString(Type.GetText());
    return Meta;
}

TResult<void> FAssetFiles::SetImport(TArray<FAssetImport>& Files, FStringView Text)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text, "The import settings");
    ENGINE_RETURN_IF_ERROR(Root);
    TArray<FString> Unused = Root->GetKeys();
    for (FAssetImport& File : Files)
    {
        FAssetMeta Meta;
        Meta.Type = FString(File.Type->Name.GetText());
        const FImportSettings Import = FAssetMetaFile::FindImport(Meta);
        if (Import.Struct == nullptr || File.Replaced.IsSet())
        {
            continue;
        }
        TArray<FString> Unknown;
        ENGINE_RETURN_IF_ERROR(FPropertyText::Read(*Import.Struct, Import.Values, Text, "", &Unknown));
        File.Meta = MoveTemp(Meta);
        for (int32 Index = Unused.Num() - 1; Index >= 0; --Index)
        {
            if (!Unknown.Contains(Unused[Index]))
            {
                Unused.RemoveAt(Index);
            }
        }
    }
    if (!Unused.IsEmpty())
    {
        return MakeError("No new file here has the import setting '{}'.", Unused[0]);
    }
    return {};
}

TOptional<FAssetEntry> FAssetFiles::FindNamed(FStringView Path, FName Type, const FAuthoringCommandContext& Context)
{
    const FString Wanted = FPath::Normalize(Path);
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (Entry.Type == Type && FPath::Normalize(Entry.SourcePath).Equals(Wanted, ECaseSensitivity::Insensitive))
        {
            return Entry;
        }
    }
    return {};
}

TResult<FAssetId> FAssetFiles::ImportOne(const FAssetImport& File, FStringView Folder,
    const FAuthoringCommandContext& Context, TArray<FAssetMove>& OutMoves)
{
    // One that takes another's place keeps its id
    FAssetMeta Meta = File.Meta;
    FString Directory = FString(Folder);
    FString Name = FPath::GetBaseFileName(File.Source);
    if (File.Replaced.IsSet())
    {
        Directory = FPath::GetDirectory(File.Replaced->SourcePath);
        Name = FPath::GetBaseFileName(File.Replaced->SourcePath);
        ENGINE_RETURN_IF_ERROR(FAssetMoves::Make(
            OutMoves, FAssetMoves::MakeDelete(File.Replaced->SourcePath, EAssetMoveType::File, Context), Context));
    }
    else
    {
        Meta.Id = FAssetId::New();
    }
    FAssetMove Made;
    Made.After = FAssetChangeFile::FindFreePath(Directory, Name, FPath::GetDottedExtension(File.Source));
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Make(OutMoves, Made, Context));
    ENGINE_RETURN_IF_ERROR(FFileSystem::CopyFile(File.Source, Made.After));
    ENGINE_RETURN_IF_ERROR(FAssetMetaFile::Save(Meta, FAssetMetaFile::GetMetaPath(Made.After)));
    return Meta.Id;
}

FAssetMeta FAssetFiles::FindAlike(FStringView Folder, FName Type, const FAuthoringCommandContext& Context)
{
    const FString Directory = FPath::Normalize(Folder);
    TOptional<FAssetMeta> Shared;
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (Entry.Type != Type || FPath::GetDirectory(FPath::Normalize(Entry.SourcePath)) != Directory)
        {
            continue;
        }
        FAssetMeta Meta = FAssetMetaFile::LoadOf(Entry.SourcePath);
        if (!Shared.IsSet())
        {
            Shared = MoveTemp(Meta);
        }
        else if (!Meta.HasSameImport(*Shared))
        {
            return FAssetMeta();
        }
    }
    return Shared.Get(FAssetMeta());
}

TResult<FCommandResult> FAssetFiles::Create(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no content folder.");
    }
    const FString& Name = Arguments.GetArgument("name");
    ENGINE_RETURN_IF_ERROR(FAssetCommands::CheckName(Name, "a file"));
    const FString Contents = Arguments.GetArgumentOr("text", "");
    if (const TResult<FTomlNode> Parsed = FTomlNode::Parse(Contents, Name); Parsed.IsError())
    {
        return MakeError("The text is not TOML: {}", Parsed.GetError().Message);
    }
    const TResult<FString> Folder = GetFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(*Folder));
    FAssetMove Made;
    Made.After = FAssetChangeFile::FindFreePath(*Folder, Name, ".toml");
    const FString Target = Made.After;
    TArray<FAssetMove> Moves;
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Make(Moves, MoveTemp(Made), Context));
    if (const TResult<void> Written = FFileSystem::WriteTextFile(Target, Contents); Written.IsError())
    {
        return FAssetMoves::Fail(Written.GetError(), Context);
    }
    const TResult<FAssetMeta> Meta = FAssetMetaFile::Create(Target, FAssetsAssetTypes::Data.GetText());
    if (Meta.IsError())
    {
        return FAssetMoves::Fail(Meta.GetError(), Context);
    }
    const FString Shown = FPath::GetBaseFileName(Target);
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Finish(FString::Format("Create {}", Shown), MoveTemp(Moves), Meta->Id, Context));
    FCommandResult Created(FString::Format("Created {}.", Shown));
    Created.Asset = Meta->Id.Guid;
    return Created;
}

TResult<FCommandResult> FAssetFiles::Rename(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    ENGINE_RETURN_IF_ERROR(Entry);
    const FString& Name = Arguments.GetArgument("name");
    ENGINE_RETURN_IF_ERROR(FAssetCommands::CheckName(Name, "a file"));

    // A scene's folder takes the new name too
    const FString FileName = FString::Format("{}{}", Name, FPath::GetDottedExtension(Entry->SourcePath));
    const FString Directory = FPath::GetDirectory(Entry->SourcePath);
    const FString NewSource = Context.Assets->IsFolderAsset(Entry->Type)
        ? FPath::Combine(FPath::Combine(FPath::GetDirectory(Directory), Name), FileName)
        : FPath::Combine(Directory, FileName);
    if (FPath::Normalize(NewSource) == FPath::Normalize(Entry->SourcePath))
    {
        return FCommandResult("The asset has that name already.");
    }
    FAssetMove Move;
    Move.Before = Entry->SourcePath;
    Move.After = NewSource;
    Move.Type = FAssetMoves::GetMoveType(Entry->Type, Context);
    const FString Label = FString::Format("Rename {}", MAssetRegistry::GetDisplayName(*Entry));
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Run(Label, {Move}, Entry->Id, Context));
    return FCommandResult(FString::Format("Renamed {} to {}.", MAssetRegistry::GetDisplayName(*Entry), Name));
}

TResult<FCommandResult> FAssetFiles::Duplicate(
    const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<TArray<FAssetEntry>> Entries = GetAssets(Arguments, Context, false);
    ENGINE_RETURN_IF_ERROR(Entries);
    FString Folder;
    if (Arguments.FindArgument("folder") != nullptr)
    {
        const TResult<FString> Asked = GetFolder(Arguments, Context);
        ENGINE_RETURN_IF_ERROR(Asked);
        Folder = *Asked;
    }
    const FString Name = Describe(*Entries);
    TArray<FAssetMove> Moves;
    FAssetId Last;
    for (const FAssetEntry& Entry : *Entries)
    {
        const TResult<FAssetId> Copy = DuplicateOne(Entry, Folder, Context, Moves);
        if (Copy.IsError())
        {
            return FAssetMoves::Fail(Copy.GetError(), Context);
        }
        Last = *Copy;
    }
    const FString Made = FPath::GetBaseFileName(Moves[0].After);
    const FString Message = Moves.Num() == 1 ? FString::Format("Duplicated {} as {}.", Name, Made)
                                             : FString::Format("Duplicated {}.", Name);
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Finish(FString::Format("Duplicate {}", Name), MoveTemp(Moves), Last, Context));
    FCommandResult Duplicated(Message);
    Duplicated.Asset = Last.Guid;
    return Duplicated;
}

TResult<FAssetId> FAssetFiles::DuplicateOne(const FAssetEntry& Entry, FStringView Folder,
    const FAuthoringCommandContext& Context, TArray<FAssetMove>& OutMoves)
{
    // The copy is a new asset, with an id of its own and the original's import settings
    const TResult<FAssetMeta> Original = FAssetMetaFile::Load(FAssetMetaFile::GetMetaPath(Entry.SourcePath));
    ENGINE_RETURN_IF_ERROR(Original);
    ENGINE_RETURN_IF_ERROR(CopyFiles(Entry, Folder, Context, OutMoves));
    FAssetMeta Copy = Original.GetValue();
    Copy.Id = FAssetId::New();
    ENGINE_RETURN_IF_ERROR(FAssetMetaFile::Save(Copy, FAssetMetaFile::GetMetaPath(OutMoves.Last().After)));
    return Copy.Id;
}

TResult<void> FAssetFiles::CopyFiles(const FAssetEntry& Entry, FStringView Folder,
    const FAuthoringCommandContext& Context, TArray<FAssetMove>& OutMoves)
{
    const FString Dot = FPath::GetDottedExtension(Entry.SourcePath);
    const FString Base = FPath::GetBaseFileName(Entry.SourcePath);

    // Left out, beside the original, which for a module's asset is the same folder in the project
    const bool bFolderAsset = Context.Assets->IsFolderAsset(Entry.Type);
    const FString Beside =
        FPath::Combine(Context.Assets->GetContentDirectory(), FPath::GetDirectory(Context.Assets->GetContentPath(Entry)));
    const FString Directory = !Folder.IsEmpty() ? FString(Folder) : (bFolderAsset ? FPath::GetDirectory(Beside) : Beside);
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(Directory));
    FAssetMove Made;
    Made.Type = FAssetMoves::GetMoveType(Entry.Type, Context);
    if (!bFolderAsset)
    {
        Made.After = FAssetChangeFile::FindFreePath(Directory, Base, Dot);
        ENGINE_RETURN_IF_ERROR(FAssetMoves::Make(OutMoves, Made, Context));
        return FFileSystem::CopyFile(Entry.SourcePath, Made.After);
    }

    // A copy of the whole folder, whose scene file then takes the new name and loses the old .meta
    ENGINE_RETURN_IF_ERROR(CheckFolderCopy(Entry));
    const FString NewFolder = FAssetChangeFile::FindFreePath(Directory, Base, "");
    Made.After = FPath::Combine(NewFolder, FString::Format("{}{}", FPath::GetFileName(NewFolder), Dot));
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Make(OutMoves, Made, Context));
    ENGINE_RETURN_IF_ERROR(FFileSystem::CopyDirectory(FPath::GetDirectory(Entry.SourcePath), NewFolder));
    const FString CopiedSource = FPath::Combine(NewFolder, FPath::GetFileName(Entry.SourcePath));
    if (Made.After != CopiedSource)
    {
        ENGINE_RETURN_IF_ERROR(FFileSystem::Move(CopiedSource, Made.After));
    }
    return FFileSystem::DeleteFile(FAssetMetaFile::GetMetaPath(CopiedSource));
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

TResult<FCommandResult> FAssetFiles::Move(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<TArray<FAssetEntry>> Entries = GetAssets(Arguments, Context, true);
    ENGINE_RETURN_IF_ERROR(Entries);
    const TResult<FString> Target = GetFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Target);
    TArray<FAssetMove> Moves;
    for (const FAssetEntry& Entry : *Entries)
    {
        FAssetMove Move;
        Move.Type = FAssetMoves::GetMoveType(Entry.Type, Context);
        const FString Folder = Move.Type == EAssetMoveType::FolderAsset
            ? FPath::Combine(*Target, FPath::GetFileName(FPath::GetDirectory(Entry.SourcePath)))
            : *Target;
        Move.Before = Entry.SourcePath;
        Move.After = FPath::Combine(Folder, FPath::GetFileName(Entry.SourcePath));

        // Of several, the ones in the folder already stay
        if (FPath::Normalize(Move.After) != FPath::Normalize(Move.Before))
        {
            Moves.Add(MoveTemp(Move));
        }
    }
    const FString Name = Describe(*Entries);
    if (Moves.IsEmpty())
    {
        return FCommandResult(FString::Format("{} {} in that folder already.", Name, Entries->Num() == 1 ? "is" : "are"));
    }
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Run(FString::Format("Move {}", Name), MoveTemp(Moves), (*Entries)[0].Id, Context));
    const FString Folder = *FAssetCommands::CheckFolder(Arguments.GetArgumentOr("folder", ""), *Context.Assets);
    return FCommandResult(FString::Format("Moved {} to {}.", Name, Folder.IsEmpty() ? FString("Content") : Folder));
}

TResult<FCommandResult> FAssetFiles::Delete(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<TArray<FAssetEntry>> Entries = GetAssets(Arguments, Context, true);
    ENGINE_RETURN_IF_ERROR(Entries);

    // Something that still points at an asset would break, so it takes --force
    const TResult<FString> Broken = CheckReferences(*Entries, Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Broken);

    // The files go to Saved/Deleted, under the same path, from where undo puts them back
    TArray<FAssetMove> Moves;
    for (const FAssetEntry& Entry : *Entries)
    {
        Moves.Add(FAssetMoves::MakeDelete(Entry.SourcePath, FAssetMoves::GetMoveType(Entry.Type, Context), Context));
    }
    const FString Name = Describe(*Entries);
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Run(FString::Format("Delete {}", Name), MoveTemp(Moves), (*Entries)[0].Id, Context));
    return FCommandResult(FString::Format("Deleted {}: {} in Saved/Deleted.{}", Name,
        Entries->Num() == 1 ? "its files are" : "their files are", *Broken));
}

TResult<FString> FAssetFiles::CheckReferences(
    const TArray<FAssetEntry>& Entries, const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    // What goes away together does not hold on to itself
    TArray<FAssetId> Ids;
    for (const FAssetEntry& Entry : Entries)
    {
        Ids.Add(Entry.Id);
    }
    const TArray<FAssetReference> References = FAssetCommands::FindReferences(Ids, Context);
    if (References.IsEmpty())
    {
        return FString();
    }
    const FString Count = FString::FormatCount(References.Num(), "reference", "references");
    if (Arguments.IsOn("force"))
    {
        return FString::Format(" {} now {} at nothing.", Count, References.Num() == 1 ? "points" : "point");
    }
    TArray<FString> Places;
    for (int32 Index = 0; Index < FMath::Min(References.Num(), MaxListedReferences); ++Index)
    {
        Places.Add(FString::Format("{} ({})", References[Index].Where, References[Index].Field));
    }
    return MakeError("{} will break: {}{}. Add --force to delete anyway.", Count, FString::Join(Places, ", "),
        References.Num() > MaxListedReferences ? ", ..." : "");
}

FString FAssetFiles::Describe(const TArray<FAssetEntry>& Entries)
{
    return Entries.Num() == 1 ? MAssetRegistry::GetDisplayName(Entries[0]) : FString::Format("{} assets", Entries.Num());
}

TResult<TArray<FAssetEntry>> FAssetFiles::GetAssets(
    const MCommandArguments& Arguments, const FAuthoringCommandContext& Context, bool bChanges)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no assets.");
    }

    // A name may hold a comma, so the whole text is tried first
    const FString& Text = Arguments.GetArgument("asset");
    TArray<FString> Names = {Text};
    if (Text.Contains(",") && Context.Assets->Resolve(Text).IsError())
    {
        Names = Text.Split(",", true);
    }
    TArray<FAssetEntry> Entries;
    for (const FString& Name : Names)
    {
        const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Name.TrimStartAndEnd());
        ENGINE_RETURN_IF_ERROR(Entry);
        if (bChanges)
        {
            ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
        }
        const bool bNamed = Entries.ContainsByPredicate([&Entry](const FAssetEntry& Other)
        {
            return Other.Id == Entry->Id;
        });
        if (!bNamed)
        {
            Entries.Add(*Entry);
        }
    }
    return Entries;
}

TResult<FString> FAssetFiles::GetFolder(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FString> Folder =
        FAssetCommands::CheckFolder(Arguments.GetArgumentOr("folder", ""), *Context.Assets);
    ENGINE_RETURN_IF_ERROR(Folder);
    const FString Content(Context.Assets->GetContentDirectory());
    return Folder->IsEmpty() ? Content : FPath::Combine(Content, *Folder);
}

TResult<FAssetEntry> FAssetFiles::GetAsset(
    const MCommandArguments& Arguments, const FAuthoringCommandContext& Context, bool bChanges)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no assets.");
    }
    TResult<FAssetEntry> Entry = Context.Assets->Resolve(Arguments.GetArgument("asset"));
    if (Entry.IsError() || !bChanges)
    {
        return Entry;
    }
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
    return Entry;
}

#include "Commands/Library/FAssetFiles.h"

#include "AssetImport/Library/FCook.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Assets/Library/FAssetFile.h"
#include "Assets/Library/FCookedFile.h"
#include "Assets/MAssetTypes.h"
#include "Commands/Library/FAssetMoves.h"
#include "Commands/MFreePaths.h"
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

/** The most places a refused delete lists */
static constexpr int32 MaxListedPlaces = 3;

FAssetTexts FAssetFiles::ReadTexts(const FAssetEntry& Entry, const FAuthoringCommandContext& Context)
{
    // An open scene or prefab as it is now, with what is not saved yet
    for (const MSceneDocument* const Document : GetDocuments(Context))
    {
        if (!Document->IsUntitled() && FPath::Normalize(Document->GetSceneFile()) == FPath::Normalize(Entry.File))
        {
            return ReadDocument(*Document);
        }
    }
    FAssetTexts Texts;
    Texts.bObjects = FScene::HoldsObjects(Entry.Type);
    if (Texts.bObjects)
    {
        // The head too, so text that is no whole object is still read and told
        const TResult<FString> Data = FAssetFile::LoadText(Entry.File);
        if (Data.IsError())
        {
            Texts.Unread = FFileSystem::IsFile(Entry.File) ? Data.GetError().Message : FString();
            return Texts;
        }
        Texts.Texts.Add(*Data);
        const TResult<TArray<FString>> Objects = FScene::ReadObjectTexts(FScene::GetEntitiesDirectory(*Context.Assets, Entry));
        if (Objects.IsError())
        {
            Texts.Unread = Objects.GetError().Message;
            return Texts;
        }
        Texts.Texts.Append(*Objects);
        return Texts;
    }
    const FAssetTypeDesc* const Type = Context.Assets->GetAssetTypes().FindDesc(Entry.Type);
    if (Type != nullptr && Type->bTextReferences)
    {
        ReadInto(Texts, Entry.File);
    }
    return Texts;
}

void FAssetFiles::VisitSources(const FAuthoringCommandContext& Context, TArrayView<const FAssetId> Skipped,
    const TFunction<void(const FAssetTexts& Texts, const FString& Where, FAssetId Holder)>& Visit)
{
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (!Skipped.Contains(Entry.Id))
        {
            Visit(ReadTexts(Entry, Context), Context.Assets->GetDisplayPath(Entry), Entry.Id);
        }
    }

    // An untitled scene has no file yet, but its entities count
    for (const MSceneDocument* const Document : GetDocuments(Context))
    {
        if (Document->IsUntitled())
        {
            Visit(ReadDocument(*Document), "Untitled scene", FAssetId());
        }
    }

    // The project file names the startup scene, the input actions and the game settings
    if (!Context.ProjectFile.IsEmpty())
    {
        FAssetTexts Texts;
        ReadInto(Texts, Context.ProjectFile);
        Visit(Texts, "Project Settings", FAssetId());
    }
}

FAssetTexts FAssetFiles::ReadDocument(const MSceneDocument& Document)
{
    FAssetTexts Texts;
    Texts.bObjects = true;
    for (const MEntity Entity : FScene::GetObjectEntities(Document.GetWorld()))
    {
        Texts.Texts.Add(FScene::WriteObject(Entity, Document.GetTypes(), Document.GetPrefabs()));
    }
    return Texts;
}

void FAssetFiles::ReadInto(FAssetTexts& OutTexts, FStringView Path)
{
    // An asset file is read without its head
    TResult<FString> Text = FAssetFile::IsAssetPath(Path) ? FAssetFile::LoadText(Path) : FFileSystem::ReadTextFile(Path);
    if (Text.IsOk())
    {
        OutTexts.Texts.Add(Text.StealValue());
    }
    else if (FFileSystem::IsFile(Path))
    {
        // One that is gone since the last scan holds nothing on to
        OutTexts.Unread = Text.GetError().Message;
    }
}

TResult<TArray<FFoundId>> FAssetFiles::FindIds(
    const FAssetTexts& Texts, FStringView Text, const FAuthoringCommandContext& Context)
{
    return Texts.bObjects ? FIdSearch::FindInObject(Text, EPropertyType::AssetId, Context.Types)
                          : FIdSearch::FindInFile(Text, Context.Types);
}

TArray<const MSceneDocument*> FAssetFiles::GetDocuments(const FAuthoringCommandContext& Context)
{
    TArray<const MSceneDocument*> Documents;
    if (Context.GetDocuments)
    {
        for (const MSceneDocument* const Document : Context.GetDocuments())
        {
            Documents.Add(Document);
        }
    }
    if (Context.GetScene)
    {
        Documents.AddUnique(&Context.GetScene());
    }
    return Documents;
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
        "Prepared {} of {} models for fast loading ({} up to date), {:.2f} MB to {:.2f} MB, in {:.1f} s", Cooked, Models->Num(), UpToDate,
        static_cast<double>(SourceBytes) / BytesPerMegabyte, static_cast<double>(CookedBytes) / BytesPerMegabyte,
        Milliseconds / 1000.0);
    if (!Failures.IsEmpty())
    {
        return MakeError("{}; {} could not be prepared: {}", Summary, Failures.Num(), FString::Join(Failures, "; "));
    }
    return FCommandResult(Summary);
}

TResult<TArray<FString>> FAssetFiles::GetModelsToCook(
    const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("There is no project, so there are no models to prepare.");
    }
    TArray<FString> Models;
    if (const FString Asset = Arguments.GetArgumentOr("asset", ""); !Asset.IsEmpty())
    {
        const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Asset);
        ENGINE_RETURN_IF_ERROR(Entry);
        if (Entry->Type != FAssetsAssetTypes::Mesh || !FCookedFile::CanCook(Entry->File))
        {
            return MakeError("'{}' is not a .glb model, and only those are prepared for fast loading.", Asset);
        }
        Models.Add(Entry->File);
        return Models;
    }
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (Entry.Type == FAssetsAssetTypes::Mesh && FCookedFile::CanCook(Entry.File))
        {
            Models.Add(Entry.File);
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
    MFreePaths Paths;
    FAssetId Last;
    int32 Replaced = 0;
    for (const FAssetImport& File : *Files)
    {
        const TResult<FAssetId> Id = ImportOne(File, *Folder, Context, Paths, Moves);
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

TResult<FCommandResult> FAssetFiles::Reimport(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    ENGINE_RETURN_IF_ERROR(Entry);
    const FString Source = FAssetFile::LoadMetaOf(Entry->File).Source;
    if (Source.IsEmpty())
    {
        return MakeError("{} was made here, not imported, so it has no file to import again.", MAssetRegistry::GetDisplayName(*Entry));
    }
    if (!FFileSystem::IsFile(Source))
    {
        return MakeError("{} was imported from '{}', which is gone: import it again with asset.import --asset.", MAssetRegistry::GetDisplayName(*Entry), Source);
    }
    MCommandArguments Again = Arguments;
    Again.SetArgument("file", Source);
    Again.SetArgument("asset", Entry->Id.ToString());
    Again.SetArgument("folder", FPath::Combine("Content", FPath::GetDirectory(Context.Assets->GetContentPath(*Entry))));
    return Import(Again, Context);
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
        if (File.Type == nullptr)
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
            File.Replaced = FindNamed(FAssetFile::GetPath(*Folder, FPath::GetBaseFileName(File.Source)), File.Type->Name, Context);
        }
        ENGINE_RETURN_IF_ERROR(CheckImportable(File.Source));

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
        return FAssetFile::LoadMeta(Replaced->File);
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
        const FImportSettings Import = FAssetFile::FindImport(Meta);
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
        if (Entry.Type == Type && FPath::Normalize(Entry.File).Equals(Wanted, ECaseSensitivity::Insensitive))
        {
            return Entry;
        }
    }
    return {};
}

TResult<FAssetId> FAssetFiles::ImportOne(const FAssetImport& File, FStringView Folder,
    const FAuthoringCommandContext& Context, MFreePaths& Paths, TArray<FAssetMove>& OutMoves)
{
    // One that takes another's place keeps its id
    const FString Dot = FString::Format(".{}", FAssetFile::Extension);
    FAssetMeta Meta = File.Meta;
    FAssetMove Made;
    if (File.Replaced.IsSet())
    {
        const FString& Old = File.Replaced->File;
        ENGINE_RETURN_IF_ERROR(FAssetMoves::Make(OutMoves, FAssetMoves::MakeDelete(Old, EAssetMoveType::File, Context, Paths), Context));

        // The place that just got free, which another file of this import may have had before
        Made.After = MFreePaths().Take(FPath::GetDirectory(Old), FPath::GetBaseFileName(Old), Dot);
    }
    else
    {
        Meta.Id = FAssetId::New();
        Made.After = Paths.Take(Folder, FPath::GetBaseFileName(File.Source), Dot);
    }

    // The asset file holds the original's bytes and where it was; the original is only read
    const TResult<FString> Bytes = FFileSystem::ReadTextFile(File.Source);
    ENGINE_RETURN_IF_ERROR(Bytes);
    Meta.Source = File.Source;
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Make(OutMoves, Made, Context));
    ENGINE_RETURN_IF_ERROR(FAssetFile::Save(Made.After, Meta, *Bytes));
    return Meta.Id;
}

TResult<void> FAssetFiles::CheckImportable(FStringView Source)
{
    // A .gltf whose data sits in other files cannot travel in one asset file
    if (!FPath::GetExtension(Source).Equals("gltf", ECaseSensitivity::Insensitive))
    {
        return {};
    }
    const TResult<FString> Text = FFileSystem::ReadTextFile(Source);
    ENGINE_RETURN_IF_ERROR(Text);
    for (int32 Found = Text->Find("\"uri\""); Found != IndexNone; Found = Text->Find("\"uri\"", ECaseSensitivity::Sensitive, Found + 1))
    {
        const int32 Quote = Text->Find("\"", ECaseSensitivity::Sensitive, Text->Find(":", ECaseSensitivity::Sensitive, Found) + 1);
        if (Quote != IndexNone && !Text->View().Mid(Quote + 1, 5).Equals("data:"))
        {
            return MakeError("'{}' keeps its data in other files. Export it as one .glb file, then import that.", FPath::GetFileName(Source));
        }
    }
    return {};
}

FAssetMeta FAssetFiles::FindAlike(FStringView Folder, FName Type, const FAuthoringCommandContext& Context)
{
    const FString Directory = FPath::Normalize(Folder);
    TOptional<FAssetMeta> Shared;
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (Entry.Type != Type || FPath::GetDirectory(FPath::Normalize(Entry.File)) != Directory)
        {
            continue;
        }
        FAssetMeta Meta = FAssetFile::LoadMetaOf(Entry.File);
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

TResult<const FAssetTypeDesc*> FAssetFiles::FindNewType(FStringView Name, const FAuthoringCommandContext& Context)
{
    TArray<FString> Names;
    for (const FAssetTypeDesc* const Type : Context.Assets->GetAssetTypes().GetSorted())
    {
        if (!Type->NewText.IsSet())
        {
            continue;
        }
        if (Type->Name.GetText().Equals(Name, ECaseSensitivity::Insensitive))
        {
            return Type;
        }
        Names.Add(FString(Type->Name.GetText()));
    }
    return MakeError("No new asset of the type '{}' can be made. These can: {}.", Name, FString::Join(Names, ", "));
}

TResult<FCommandResult> FAssetFiles::Create(const MCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no content folder.");
    }
    const FString& Name = Arguments.GetArgument("name");
    ENGINE_RETURN_IF_ERROR(FAssetCommands::CheckName(Name, "a file"));
    const TResult<const FAssetTypeDesc*> Found = FindNewType(Arguments.GetArgumentOr("type", FAssetsAssetTypes::Data.GetText()), Context);
    ENGINE_RETURN_IF_ERROR(Found);
    const FAssetTypeDesc& Type = **Found;
    const FString Contents = Arguments.GetArgumentOr("text", *Type.NewText);
    if (const TResult<FTomlNode> Parsed = FTomlNode::Parse(Contents, Name); Parsed.IsError())
    {
        return MakeError("The text is not TOML: {}", Parsed.GetError().Message);
    }
    const TResult<FString> Folder = GetFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(*Folder));
    FAssetMove Made;
    Made.Type = EAssetMoveType::File;
    Made.After = MFreePaths().Take(*Folder, Name, FString::Format(".{}", FAssetFile::Extension));
    const FString Target = Made.After;
    TArray<FAssetMove> Moves;
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Make(Moves, MoveTemp(Made), Context));
    if (const TResult<void> Ready = FFileSystem::CreateDirectories(FPath::GetDirectory(Target)); Ready.IsError())
    {
        return FAssetMoves::Fail(Ready.GetError(), Context);
    }
    const TResult<FAssetMeta> Meta = FAssetFile::Create(Target, Type.Name.GetText(), Contents);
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
    ENGINE_RETURN_IF_ERROR(FAssetCommands::CheckRename(*Entry, Name, *Context.Assets));
    const FString NewSource = FAssetCommands::GetRenamedPath(*Entry, Name);
    if (FPath::Normalize(NewSource) == FPath::Normalize(Entry->File))
    {
        return FCommandResult("The asset has that name already.");
    }
    FAssetMove Move;
    Move.Before = Entry->File;
    Move.After = NewSource;
    Move.Type = EAssetMoveType::File;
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
    MFreePaths Paths;
    FAssetId Last;
    for (const FAssetEntry& Entry : *Entries)
    {
        const TResult<FAssetId> Copy = DuplicateOne(Entry, Folder, Context, Paths, Moves);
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
    const FAuthoringCommandContext& Context, MFreePaths& Paths, TArray<FAssetMove>& OutMoves)
{
    // The copy is a new asset, with an id of its own and the original's import settings
    const TResult<FAssetMeta> Original = FAssetFile::LoadMeta(Entry.File);
    ENGINE_RETURN_IF_ERROR(Original);
    ENGINE_RETURN_IF_ERROR(CopyFiles(Entry, Folder, Context, Paths, OutMoves));
    FAssetMeta Copy = Original.GetValue();
    Copy.Id = FAssetId::New();
    ENGINE_RETURN_IF_ERROR(FAssetFile::SaveMeta(OutMoves.Last().After, Copy));

    // A scene's or prefab's entity files are copied into the folder of the new id
    const FString Owned = GetOwnFolder(Entry, Context);
    if (!Owned.IsEmpty() && FFileSystem::IsDirectory(Owned))
    {
        FAssetMove Made;
        Made.Type = EAssetMoveType::Folder;
        Made.After = FPath::Combine(Context.Assets->GetContentDirectory(), Copy.Id.ToString());
        ENGINE_RETURN_IF_ERROR(FAssetMoves::Make(OutMoves, Made, Context));
        ENGINE_RETURN_IF_ERROR(FFileSystem::CopyDirectory(Owned, Made.After));
    }
    return Copy.Id;
}

TResult<void> FAssetFiles::CopyFiles(const FAssetEntry& Entry, FStringView Folder,
    const FAuthoringCommandContext& Context, MFreePaths& Paths, TArray<FAssetMove>& OutMoves)
{
    const FString Dot = FPath::GetDottedExtension(Entry.File);
    const FString Base = FPath::GetBaseFileName(Entry.File);

    // Left out, beside the original, which for a module's asset is the same folder in the project
    const FString Beside =
        FPath::Combine(Context.Assets->GetContentDirectory(), FPath::GetDirectory(Context.Assets->GetContentPath(Entry)));
    const FString Directory = !Folder.IsEmpty() ? FString(Folder) : Beside;
    ENGINE_RETURN_IF_ERROR(FFileSystem::CreateDirectories(Directory));
    FAssetMove Made;
    Made.Type = EAssetMoveType::File;
    Made.After = Paths.Take(Directory, Base, Dot);
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Make(OutMoves, Made, Context));
    return FFileSystem::CopyFile(Entry.File, Made.After);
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
        Move.Type = EAssetMoveType::File;
        Move.Before = Entry.File;
        Move.After = FPath::Combine(*Target, FPath::GetFileName(Entry.File));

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
    MFreePaths Paths;
    for (const FAssetEntry& Entry : *Entries)
    {
        Moves.Add(FAssetMoves::MakeDelete(Entry.File, EAssetMoveType::File, Context, Paths));
        const FString Owned = GetOwnFolder(Entry, Context);
        if (!Owned.IsEmpty() && FFileSystem::IsDirectory(Owned))
        {
            Moves.Add(FAssetMoves::MakeDelete(Owned, EAssetMoveType::Folder, Context, Paths));
        }
    }
    const FString Name = Describe(*Entries);
    ENGINE_RETURN_IF_ERROR(FAssetMoves::Run(FString::Format("Delete {}", Name), MoveTemp(Moves), (*Entries)[0].Id, Context));
    return FCommandResult(FString::Format("Deleted {}: {} in Saved/Deleted.{}", Name,
        Entries->Num() == 1 ? "its file is" : "their files are", *Broken));
}

FString FAssetFiles::GetOwnFolder(const FAssetEntry& Entry, const FAuthoringCommandContext& Context)
{
    return FScene::HoldsObjects(Entry.Type) ? FPath::GetDirectory(FScene::GetEntitiesDirectory(*Context.Assets, Entry)) : FString();
}

template <typename PlaceType>
FString FAssetFiles::List(const TArray<PlaceType>& Places, FString PlaceType::*Where, FString PlaceType::*What)
{
    TArray<FString> Lines;
    for (int32 Index = 0; Index < FMath::Min(Places.Num(), MaxListedPlaces); ++Index)
    {
        Lines.Add(FString::Format("{} ({})", Places[Index].*Where, Places[Index].*What));
    }
    return FString::Join(Lines, ", ") + (Places.Num() > MaxListedPlaces ? ", ..." : "");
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
    const FAssetUsers Users = FAssetCommands::FindUsers(Ids, Context);
    if (Users.IsEmpty())
    {
        return FString();
    }
    const bool bForce = Arguments.IsOn("force");
    FString Message;
    if (const int32 Number = Users.References.Num(); Number > 0)
    {
        const FString Count = FString::FormatCount(Number, "reference", "references");
        const FString Places = List(Users.References, &FAssetReference::Where, &FAssetReference::Field);
        Message = bForce ? FString::Format(" {} now {} at nothing.", Count, Number == 1 ? "points" : "point")
                         : FString::Format("{} will break: {}. ", Count, Places);
    }
    if (const int32 Number = Users.Unread.Num(); Number > 0)
    {
        const FString Count = FString::FormatCount(Number, "file", "files");
        const FString Places = List(Users.Unread, &FUnreadAsset::Where, &FUnreadAsset::Reason);
        Message += bForce ? FString::Format(" {} could not be read and may point at nothing now.", Count)
                          : FString::Format("{} cannot be read and may use it too: {}. ", Count, Places);
    }
    return bForce ? TResult<FString>(MoveTemp(Message)) : MakeError("{}Add --force to delete anyway.", Message);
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

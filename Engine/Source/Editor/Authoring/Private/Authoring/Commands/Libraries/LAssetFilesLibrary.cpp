#include "Authoring/Commands/Libraries/LAssetFilesLibrary.h"

#include "Assets/Libraries/LAssetFileLibrary.h"
#include "Assets/Libraries/LAssetTablesLibrary.h"
#include "Assets/Libraries/LCookedFileLibrary.h"
#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Authoring/AssetImport/Libraries/LCookLibrary.h"
#include "Authoring/Commands/Libraries/LAssetMovesLibrary.h"
#include "Authoring/Commands/Objects/MAssetMentions.h"
#include "Authoring/Commands/Objects/MFreePaths.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/FileSystem/Libraries/LFileSystemLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Jobs/Objects/MJobSystem.h"
#include "Core/Reflection/Libraries/LPropertyTextLibrary.h"
#include "Core/Toml/Types/FTomlNode.h"
#include "World/Scenes/Libraries/LSceneLibrary.h"
#include "World/Types/FWorldAssetTypes.h"

static constexpr FLogCategory LogCook = FLogCategory("Cook");

/** The bytes in a megabyte, for the cook's summary */
static constexpr double BytesPerMegabyte = 1048576.0;

/** How many assets other modules cook at once. Each can run a program of its own, such as the shader compiler */
static constexpr int32 MaxCooksAtOnce = 4;

/** The most places a refused delete lists */
static constexpr int32 MaxListedPlaces = 3;

const MSceneDocument* LAssetFilesLibrary::FindDocument(const FAssetEntry& Entry, const FAuthoringCommandContext& Context)
{
    if (!LSceneLibrary::HoldsObjects(Entry.Type))
    {
        return nullptr;
    }
    const FString File = LPathLibrary::Normalize(Entry.File);
    for (const MSceneDocument* const Document : GetDocuments(Context))
    {
        if (!Document->IsUntitled() && LPathLibrary::Normalize(Document->GetSceneFile()) == File)
        {
            return Document;
        }
    }
    return nullptr;
}

FAssetTexts LAssetFilesLibrary::ReadTexts(const FAssetEntry& Entry, const FAuthoringCommandContext& Context)
{
    // An open scene or prefab as it is now, with what is not saved yet
    if (const MSceneDocument* const Document = FindDocument(Entry, Context); Document != nullptr)
    {
        return ReadDocument(*Document);
    }
    FAssetTexts Texts;
    Texts.bObjects = LSceneLibrary::HoldsObjects(Entry.Type);
    if (Texts.bObjects)
    {
        // The head too, so text that is no whole object is still read and told
        const TResult<FString> Data = LAssetFileLibrary::LoadText(Entry.File);
        if (Data.IsError())
        {
            Texts.Unread = LFileSystemLibrary::IsFile(Entry.File) ? Data.GetError().Message : FString();
            return Texts;
        }
        Texts.Texts.Add(*Data);
        const TResult<TArray<FString>> Objects = LSceneLibrary::ReadObjectTexts(LSceneLibrary::GetEntitiesDirectory(*Context.Assets, Entry));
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
        return Texts;
    }

    // The head of any other asset can name some too, such as the normal map of a texture. Its first table is the asset itself
    const TResult<FString> Head = LAssetFileLibrary::LoadHead(Entry.File);
    if (const int32 Settings = Head.IsOk() ? Head->Find("\n[") : IndexNone; Settings != IndexNone)
    {
        Texts.Texts.Add(FString(FStringView(*Head).Mid(Settings)));
    }
    return Texts;
}

void LAssetFilesLibrary::VisitSources(const FAuthoringCommandContext& Context, TArrayView<const FAssetId> Wanted,
    const TFunction<void(const FAssetTexts& Texts, const FString& Where, FAssetId Holder)>& Visit)
{
    if (Context.Mentions != nullptr)
    {
        Context.Mentions->ForgetChanged(*Context.Assets);
    }
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (Wanted.Contains(Entry.Id))
        {
            continue;
        }

        // What an open document names changes with each edit, so only files are remembered
        const bool bKeeps = Context.Mentions != nullptr && FindDocument(Entry, Context) == nullptr;
        if (bKeeps && !Wanted.IsEmpty() && !Context.Mentions->MayMention(Entry.Id, Wanted))
        {
            continue;
        }
        const FAssetTexts Texts = ReadTexts(Entry, Context);
        if (bKeeps && Texts.Unread.IsEmpty())
        {
            Context.Mentions->Keep(Entry.Id, Texts.Texts);
        }
        Visit(Texts, Context.Assets->GetDisplayPath(Entry), Entry.Id);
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

FAssetTexts LAssetFilesLibrary::ReadDocument(const MSceneDocument& Document)
{
    FAssetTexts Texts;
    Texts.bObjects = true;
    for (const FEntity Entity : LSceneLibrary::GetObjectEntities(Document.GetWorld()))
    {
        Texts.Texts.Add(LSceneLibrary::WriteObject(Entity, Document.GetTypes(), Document.GetPrefabs()));
    }
    return Texts;
}

void LAssetFilesLibrary::ReadInto(FAssetTexts& OutTexts, FStringView Path)
{
    // An asset file is read without its head
    TResult<FString> Text = LAssetFileLibrary::IsAssetPath(Path) ? LAssetFileLibrary::LoadText(Path) : LFileSystemLibrary::ReadTextFile(Path);
    if (Text.IsOk())
    {
        OutTexts.Texts.Add(Text.StealValue());
    }
    else if (LAssetFileLibrary::Exists(Path))
    {
        // One that is gone since the last scan holds nothing on to
        OutTexts.Unread = Text.GetError().Message;
    }
}

TResult<TArray<FFoundId>> LAssetFilesLibrary::FindIds(
    const FAssetTexts& Texts, FStringView Text, const FAuthoringCommandContext& Context)
{
    return Texts.bObjects ? LIdSearchLibrary::FindInObject(Text, EPropertyType::AssetId, Context.Types)
                          : LIdSearchLibrary::FindInFile(Text, Context.Types);
}

TArray<const MSceneDocument*> LAssetFilesLibrary::GetDocuments(const FAuthoringCommandContext& Context)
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
TResult<FCommandResult> LAssetFilesLibrary::Cook(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    TResult<TArray<FAssetEntry>> Models = GetAssetsToCook(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Models);
    TArray<FAssetEntry> Others;
    for (const FAssetEntry& Entry : *Models)
    {
        if (Entry.Type != FAssetsAssetTypes::Mesh)
        {
            Others.Add(Entry);
        }
    }
    Models->RemoveAll([](const FAssetEntry& Entry) { return Entry.Type != FAssetsAssetTypes::Mesh; });

    // A model that cannot be cooked does not stop the others; every failure is reported at the end
    MJobSystem Jobs(MJobSystem::GetDefaultWorkerCount());
    const FString Directory = LCookedFileLibrary::GetDirectory(Context.Assets->GetContentDirectory());
    TArray<FString> Failures;
    int32 Cooked = 0;
    int64 SourceBytes = 0;
    int64 CookedBytes = 0;
    double Milliseconds = 0.0;
    for (const FAssetEntry& Entry : *Models)
    {
        const FString& Model = Entry.File;
        const TResult<LCookLibrary::FReport> Report = LCookLibrary::CookModel(Model, Directory, Jobs);
        if (Report.IsError())
        {
            Failures.Add(FString::Format("{}: {}", LPathLibrary::GetBaseFileName(Model), Report.GetError().Message));
            continue;
        }
        LLogLibrary::Info(LogCook, "{}", LCookLibrary::Describe(*Report));
        Cooked += Report->bUpToDate ? 0 : 1;
        SourceBytes += Report->bUpToDate ? 0 : Report->SourceBytes;
        CookedBytes += Report->CookedBytes;
        Milliseconds += Report->Milliseconds;
    }
    const int32 UpToDate = Models->Num() - Cooked - Failures.Num();
    const TArray<FString> OtherFailures = CookOthers(Others, *Context.Assets, Directory, Jobs);
    TArray<FString> Done;
    if (!Models->IsEmpty() || Others.IsEmpty())
    {
        Done.Add(FString::Format("Prepared {} of {} models for fast loading ({} up to date), {:.2f} MB to {:.2f} MB, in {:.1f} s", Cooked, Models->Num(), UpToDate,
            static_cast<double>(SourceBytes) / BytesPerMegabyte, static_cast<double>(CookedBytes) / BytesPerMegabyte, Milliseconds / 1000.0));
    }
    if (!Others.IsEmpty())
    {
        Done.Add(FString::Format("Made the files of {} of {} other assets", Others.Num() - OtherFailures.Num(), Others.Num()));
    }
    const FString Summary = FString::Join(Done, "; ");
    Failures.Append(OtherFailures);
    if (!Failures.IsEmpty())
    {
        return MakeError("{}; {} could not be prepared: {}", Summary, Failures.Num(), FString::Join(Failures, "; "));
    }
    return FCommandResult(Summary);
}

TArray<FString> LAssetFilesLibrary::CookOthers(const TArray<FAssetEntry>& Entries, const MAssetRegistry& Assets, FStringView Directory, MJobSystem& Jobs)
{
    TArray<TOptional<FString>> Errors;
    Errors.SetNum(Entries.Num());
    const int32 Lanes = LMathLibrary::Min(Entries.Num(), MaxCooksAtOnce);
    Jobs.ParallelFor(Lanes, 1, [&](int32 Begin, int32 End, int32)
    {
        for (int32 Lane = Begin; Lane < End; ++Lane)
        {
            for (int32 Index = Lane; Index < Entries.Num(); Index += Lanes)
            {
                const FAssetEntry& Entry = Entries[Index];
                const TResult<void> Cooked = Assets.GetAssetTypes().FindDesc(Entry.Type)->Cook(Assets, Entry, Directory);
                if (Cooked.IsError())
                {
                    Errors[Index] = FString::Format("{}: {}", MAssetRegistry::GetDisplayName(Entry), Cooked.GetError().Message);
                }
            }
        }
    });
    TArray<FString> Failures;
    for (const TOptional<FString>& Error : Errors)
    {
        if (Error.IsSet())
        {
            Failures.Add(*Error);
        }
    }
    return Failures;
}

TResult<TArray<FAssetEntry>> LAssetFilesLibrary::GetAssetsToCook(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("There is no project, so there are no assets to prepare.");
    }
    const auto CanCook = [&Context](const FAssetEntry& Entry)
    {
        const FAssetTypeDesc* const Type = Context.Assets->GetAssetTypes().FindDesc(Entry.Type);
        return Entry.Type == FAssetsAssetTypes::Mesh ? LCookedFileLibrary::CanCook(Entry.File) : Type != nullptr && Type->Cook;
    };
    TArray<FAssetEntry> Found;
    if (const FString Asset = Arguments.GetArgumentOr("asset", ""); !Asset.IsEmpty())
    {
        const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Asset);
        ENGINE_RETURN_IF_ERROR(Entry);
        if (!CanCook(*Entry))
        {
            return MakeError("Nothing is prepared for '{}'. Only .glb models and material graphs need it.", Asset);
        }
        Found.Add(*Entry);
        return Found;
    }
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (CanCook(Entry))
        {
            Found.Add(Entry);
        }
    }
    return Found;
}

TResult<FCommandResult> LAssetFilesLibrary::Import(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<TArray<FAssetImport>> Files = PlanImport(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Files);
    const TResult<FString> Folder = GetFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Folder);
    if (LAssetFileLibrary::IsAssetPath(*Folder))
    {
        return MakeError("Files cannot be imported into a data table. Choose a folder.");
    }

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
            return LAssetMovesLibrary::Fail(Id.GetError(), Context);
        }
        Last = *Id;
        Replaced += File.Replaced.IsSet() ? 1 : 0;
    }
    const FString Name = LPathLibrary::GetBaseFileName(Moves.Last().After);
    const int32 New = Files->Num() - Replaced;
    const FString What = Files->Num() == 1 ? Name : FString::FormatCount(Files->Num(), "file", "files");
    const FString Label = FString::Format("{} {}", New == 0 ? "Replace" : "Import", What);
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Finish(Label, MoveTemp(Moves), Last, Context));
    FCommandResult Imported(Replaced == 0 || New == 0 ? FString::Format("{} {}.", New == 0 ? "Replaced" : "Imported", What)
                                                      : FString::Format("Imported {} and replaced {}.", New, Replaced));
    Imported.Asset = Last.Guid;
    return Imported;
}

TResult<FCommandResult> LAssetFilesLibrary::Reimport(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    ENGINE_RETURN_IF_ERROR(Entry);
    const FString Source = LAssetFileLibrary::LoadMetaOf(Entry->File).Source;
    if (Source.IsEmpty())
    {
        return MakeError("{} was made here, not imported, so it has no file to import again.", MAssetRegistry::GetDisplayName(*Entry));
    }
    if (!LFileSystemLibrary::IsFile(Source))
    {
        return MakeError("{} was imported from '{}', which is gone: import it again with asset.import --asset.", MAssetRegistry::GetDisplayName(*Entry), Source);
    }
    FCommandArguments Again = Arguments;
    Again.SetArgument("file", Source);
    Again.SetArgument("asset", Entry->Id.ToString());
    Again.SetArgument("folder", LPathLibrary::Combine("Content", LPathLibrary::GetDirectory(Context.Assets->GetContentPath(*Entry))));
    return Import(Again, Context);
}

TResult<TArray<FAssetImport>> LAssetFilesLibrary::PlanImport(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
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
    const bool bNamed = Arguments.FindArgument("asset") != nullptr;
    const bool bReplaces = !bNamed && Arguments.IsOn("replace");
    const TMap<FString, FAssetEntry> ByPath = bReplaces ? GetByPath(Context) : TMap<FString, FAssetEntry>();
    for (const FString& Source : Sources)
    {
        FAssetImport File;
        File.Source = LPathLibrary::Normalize(Source);
        if (LFileSystemLibrary::IsDirectory(File.Source))
        {
            return MakeError("'{}' is a folder: give the files in it.", LPathLibrary::GetFileName(File.Source));
        }
        if (!LFileSystemLibrary::IsFile(File.Source))
        {
            return MakeError("There is no file at '{}'.", File.Source);
        }
        File.Type = Context.Assets->GetAssetTypes().FindByExtension(LPathLibrary::GetExtension(File.Source));
        if (File.Type == nullptr)
        {
            const TArray<FString> Known = Context.Assets->GetAssetTypes().GetFileExtensions();
            return MakeError("'{}' is not a type of file that can be imported. These are: {}.",
                LPathLibrary::GetFileName(File.Source), FString::Join(Known, ", "));
        }

        // The asset it takes the place of: the one named, or the one of that name in the folder
        if (bNamed)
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
        else if (bReplaces)
        {
            const FString Path = LAssetFileLibrary::GetPath(*Folder, LPathLibrary::GetBaseFileName(File.Source));
            const FAssetEntry* const There = ByPath.Find(LPathLibrary::Normalize(Path).ToLower());
            if (There != nullptr && There->Type == File.Type->Name)
            {
                File.Replaced = *There;
            }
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

TResult<FAssetMeta> LAssetFilesLibrary::GetImportMeta(const TOptional<FAssetEntry>& Replaced, FName Type, FStringView Folder,
    const FAuthoringCommandContext& Context)
{
    if (Replaced.IsSet())
    {
        return LAssetFileLibrary::LoadMeta(Replaced->File);
    }
    FAssetMeta Meta = FindAlike(Folder, Type, Context);
    Meta.Id = FAssetId();
    Meta.Type = FString(Type.GetText());
    return Meta;
}

TResult<void> LAssetFilesLibrary::SetImport(TArray<FAssetImport>& Files, FStringView Text)
{
    const TResult<FTomlNode> Root = FTomlNode::Parse(Text, "The import settings");
    ENGINE_RETURN_IF_ERROR(Root);
    TArray<FString> Unused = Root->GetKeys();
    for (FAssetImport& File : Files)
    {
        FAssetMeta Meta;
        Meta.Type = FString(File.Type->Name.GetText());
        const FImportSettings Import = LAssetFileLibrary::FindImport(Meta);
        if (Import.Struct == nullptr || File.Replaced.IsSet())
        {
            continue;
        }
        TArray<FString> Unknown;
        ENGINE_RETURN_IF_ERROR(LPropertyTextLibrary::Read(*Import.Struct, Import.Values, Text, "", &Unknown));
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

TMap<FString, FAssetEntry> LAssetFilesLibrary::GetByPath(const FAuthoringCommandContext& Context)
{
    TMap<FString, FAssetEntry> Assets;
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        Assets.Add(LPathLibrary::Normalize(Entry.File).ToLower(), Entry);
    }
    return Assets;
}

TResult<FAssetId> LAssetFilesLibrary::ImportOne(const FAssetImport& File, FStringView Folder,
    const FAuthoringCommandContext& Context, MFreePaths& Paths, TArray<FAssetMove>& OutMoves)
{
    // One that takes another's place keeps its id
    const FString Dot = FString::Format(".{}", LAssetFileLibrary::Extension);
    FAssetMeta Meta = File.Meta;
    FAssetMove Made;
    if (File.Replaced.IsSet())
    {
        const FString& Old = File.Replaced->File;
        ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Make(OutMoves, LAssetMovesLibrary::MakeDelete(Old, EAssetMoveType::File, Context, Paths), Context));

        // The place that just got free, which another file of this import may have had before
        Made.After = MFreePaths().Take(LPathLibrary::GetDirectory(Old), LPathLibrary::GetBaseFileName(Old), Dot);
    }
    else
    {
        Meta.Id = FAssetId::New();
        Made.After = Paths.Take(Folder, LPathLibrary::GetBaseFileName(File.Source), Dot);
    }

    // The asset file holds the original's bytes and where it was; the original is only read
    const TResult<FString> Bytes = LFileSystemLibrary::ReadTextFile(File.Source);
    ENGINE_RETURN_IF_ERROR(Bytes);
    Meta.Source = File.Source;
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Make(OutMoves, Made, Context));
    ENGINE_RETURN_IF_ERROR(LAssetFileLibrary::Save(Made.After, Meta, *Bytes));
    return Meta.Id;
}

TResult<void> LAssetFilesLibrary::CheckImportable(FStringView Source)
{
    // A .gltf whose data sits in other files cannot travel in one asset file
    if (!LPathLibrary::GetExtension(Source).Equals("gltf", ECaseSensitivity::Insensitive))
    {
        return {};
    }
    const TResult<FString> Text = LFileSystemLibrary::ReadTextFile(Source);
    ENGINE_RETURN_IF_ERROR(Text);
    for (int32 Found = Text->Find("\"uri\""); Found != IndexNone; Found = Text->Find("\"uri\"", ECaseSensitivity::Sensitive, Found + 1))
    {
        const int32 Quote = Text->Find("\"", ECaseSensitivity::Sensitive, Text->Find(":", ECaseSensitivity::Sensitive, Found) + 1);
        if (Quote != IndexNone && !Text->View().Mid(Quote + 1, 5).Equals("data:"))
        {
            return MakeError("'{}' keeps its data in other files. Export it as one .glb file, then import that.", LPathLibrary::GetFileName(Source));
        }
    }
    return {};
}

FAssetMeta LAssetFilesLibrary::FindAlike(FStringView Folder, FName Type, const FAuthoringCommandContext& Context)
{
    const FString Directory = LPathLibrary::Normalize(Folder);
    TOptional<FAssetMeta> Shared;
    for (const FAssetEntry& Entry : Context.Assets->GetEntries())
    {
        if (Entry.Type != Type || LPathLibrary::GetDirectory(LPathLibrary::Normalize(Entry.File)) != Directory)
        {
            continue;
        }
        FAssetMeta Meta = LAssetFileLibrary::LoadMetaOf(Entry.File);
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

TResult<const FAssetTypeDesc*> LAssetFilesLibrary::FindNewType(FStringView Name, const FAuthoringCommandContext& Context)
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

TResult<FCommandResult> LAssetFilesLibrary::Create(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no content folder.");
    }
    const FString& Name = Arguments.GetArgument("name");
    ENGINE_RETURN_IF_ERROR(LAssetCommandsLibrary::CheckName(Name, "a file"));
    const TResult<FString> Folder = GetFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Folder);

    // A new row is what the other rows of its table are, unless it says so
    FString Kind = LAssetFileLibrary::IsAssetPath(*Folder) ? FindTableKind(*Folder) : FString();
    const bool bOwnType = !Kind.IsEmpty() && Context.Assets->GetAssetTypes().FindDesc(FName::FromRuntime(Kind)) != nullptr;
    const TResult<const FAssetTypeDesc*> Found = FindNewType(Arguments.GetArgumentOr("type", bOwnType ? Kind.View() : FAssetsAssetTypes::Data.GetText()), Context);
    ENGINE_RETURN_IF_ERROR(Found);
    const FAssetTypeDesc& Type = **Found;
    const FString Contents = Arguments.GetArgumentOr("text", !Kind.IsEmpty() && !bOwnType ? FString::Format("[{}]\n", Kind) : FString(*Type.NewText));
    if (const TResult<FTomlNode> Parsed = FTomlNode::Parse(Contents, Name); Parsed.IsError())
    {
        return MakeError("The text is not TOML: {}", Parsed.GetError().Message);
    }
    ENGINE_RETURN_IF_ERROR(CheckFits(*Folder, &Type, Contents, Kind));
    FAssetMove Made;
    Made.Type = EAssetMoveType::File;
    Made.After = MFreePaths().Take(*Folder, Name, FString::Format(".{}", LAssetFileLibrary::Extension));
    const FString Target = Made.After;
    TArray<FAssetMove> Moves;
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Make(Moves, MoveTemp(Made), Context));
    const TResult<FAssetMeta> Meta = LAssetFileLibrary::Create(Target, Type.Name.GetText(), Contents);
    if (Meta.IsError())
    {
        return LAssetMovesLibrary::Fail(Meta.GetError(), Context);
    }
    const FString Shown = LPathLibrary::GetBaseFileName(Target);
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Finish(FString::Format("Create {}", Shown), MoveTemp(Moves), Meta->Id, Context));
    FCommandResult Created(FString::Format("Created {}.", Shown));
    Created.Asset = Meta->Id.Guid;
    return Created;
}

TResult<FCommandResult> LAssetFilesLibrary::Rename(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FAssetEntry> Entry = GetAsset(Arguments, Context, true);
    ENGINE_RETURN_IF_ERROR(Entry);
    const FString& Name = Arguments.GetArgument("name");
    ENGINE_RETURN_IF_ERROR(LAssetCommandsLibrary::CheckRename(*Entry, Name, *Context.Assets));
    const FString NewSource = LAssetCommandsLibrary::GetRenamedPath(*Entry, Name);
    if (LPathLibrary::Normalize(NewSource) == LPathLibrary::Normalize(Entry->File))
    {
        return FCommandResult("The asset has that name already.");
    }
    FAssetMove Move;
    Move.Before = Entry->File;
    Move.After = NewSource;
    Move.Type = EAssetMoveType::File;
    const FString Label = FString::Format("Rename {}", MAssetRegistry::GetDisplayName(*Entry));
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Run(Label, {Move}, Entry->Id, Context));
    return FCommandResult(FString::Format("Renamed {} to {}.", MAssetRegistry::GetDisplayName(*Entry), Name));
}

TResult<FCommandResult> LAssetFilesLibrary::Duplicate(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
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
            return LAssetMovesLibrary::Fail(Copy.GetError(), Context);
        }
        Last = *Copy;
    }
    const FString Made = LPathLibrary::GetBaseFileName(Moves[0].After);
    const FString Message = Moves.Num() == 1 ? FString::Format("Duplicated {} as {}.", Name, Made)
                                             : FString::Format("Duplicated {}.", Name);
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Finish(FString::Format("Duplicate {}", Name), MoveTemp(Moves), Last, Context));
    FCommandResult Duplicated(Message);
    Duplicated.Asset = Last.Guid;
    return Duplicated;
}

TResult<FAssetId> LAssetFilesLibrary::DuplicateOne(const FAssetEntry& Entry, FStringView Folder,
    const FAuthoringCommandContext& Context, MFreePaths& Paths, TArray<FAssetMove>& OutMoves)
{
    // The copy is a new asset, with an id of its own and the original's import settings
    const TResult<FAssetMeta> Original = LAssetFileLibrary::LoadMeta(Entry.File);
    ENGINE_RETURN_IF_ERROR(Original);
    ENGINE_RETURN_IF_ERROR(CopyFiles(Entry, Folder, Context, Paths, OutMoves));
    FAssetMeta Copy = Original.GetValue();
    Copy.Id = FAssetId::New();
    if (Entry.Type == FAssetsAssetTypes::DataTable)
    {
        ENGINE_RETURN_IF_ERROR(RenewRows(OutMoves.Last().After));
    }
    ENGINE_RETURN_IF_ERROR(LAssetFileLibrary::SaveMeta(OutMoves.Last().After, Copy));

    // A scene's or prefab's entity files are copied into the folder of the new id
    const FString Owned = GetOwnFolder(Entry, Context);
    if (!Owned.IsEmpty() && LFileSystemLibrary::IsDirectory(Owned))
    {
        FAssetMove Made;
        Made.Type = EAssetMoveType::Folder;
        Made.After = LPathLibrary::Combine(Context.Assets->GetContentDirectory(), Copy.Id.ToString());
        ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Make(OutMoves, Made, Context));
        ENGINE_RETURN_IF_ERROR(LFileSystemLibrary::CopyDirectory(Owned, Made.After));
    }
    return Copy.Id;
}

TResult<void> LAssetFilesLibrary::CopyFiles(const FAssetEntry& Entry, FStringView Folder,
    const FAuthoringCommandContext& Context, MFreePaths& Paths, TArray<FAssetMove>& OutMoves)
{
    const FString Dot = LPathLibrary::GetDottedExtension(Entry.File);
    const FString Base = LPathLibrary::GetBaseFileName(Entry.File);

    // Left out, beside the original, which for a module's asset is the same folder in the project
    const FString Beside =
        LPathLibrary::Combine(Context.Assets->GetContentDirectory(), LPathLibrary::GetDirectory(Context.Assets->GetContentPath(Entry)));
    const FString Directory = !Folder.IsEmpty() ? FString(Folder) : Beside;
    const TResult<FString> Whole = LAssetFileLibrary::LoadWhole(Entry.File);
    ENGINE_RETURN_IF_ERROR(Whole);
    FString Kind;
    ENGINE_RETURN_IF_ERROR(CheckFits(Directory, Context.Assets->GetAssetTypes().FindDesc(Entry.Type), LAssetFileLibrary::GetData(*Whole), Kind));
    FAssetMove Made;
    Made.Type = EAssetMoveType::File;
    Made.After = Paths.Take(Directory, Base, Dot);
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Make(OutMoves, Made, Context));
    return LAssetFileLibrary::SaveWhole(Made.After, *Whole);
}

TResult<void> LAssetFilesLibrary::RenewRows(const FString& Table)
{
    TResult<TArray<FAssetRow>> Rows = LAssetTablesLibrary::ReadRows(Table);
    ENGINE_RETURN_IF_ERROR(Rows);
    TMap<FString, FString> Ids;
    for (const FAssetRow& Row : *Rows)
    {
        const TResult<FAssetMeta> Meta = LAssetFileLibrary::ParseMeta(LAssetFileLibrary::GetHead(Row.Text), Row.Name);
        ENGINE_RETURN_IF_ERROR(Meta);
        Ids.Add(Meta->Id.ToString(), FAssetId::New().ToString());
    }

    // Rows that use other rows of the table now use the copies
    for (FAssetRow& Row : *Rows)
    {
        for (const auto& [Old, New] : Ids)
        {
            Row.Text = Row.Text.Replace(Old, New);
        }
    }
    return LAssetFileLibrary::SaveData(Table, LAssetTablesLibrary::WriteRows(*Rows));
}

FString LAssetFilesLibrary::FindKind(FName Type, FStringView Text)
{
    if (Type != FAssetsAssetTypes::Data)
    {
        return FString(Type.GetText());
    }
    const TResult<TArray<FString>> Names = LPropertyTextLibrary::GetTableNames(Text);
    return Names.IsOk() && !Names->IsEmpty() ? (*Names)[0] : FString();
}

FString LAssetFilesLibrary::FindTableKind(FStringView Table)
{
    const TResult<TArray<FAssetRow>> Rows = LAssetTablesLibrary::ReadRows(Table);
    if (Rows.IsError() || Rows->IsEmpty())
    {
        return FString();
    }
    const FString& First = (*Rows)[0].Text;
    const TResult<FAssetMeta> Meta = LAssetFileLibrary::ParseMeta(LAssetFileLibrary::GetHead(First), Table);
    return Meta.IsOk() ? FindKind(FName::FromRuntime(Meta->Type), LAssetFileLibrary::GetData(First)) : FString();
}

TResult<void> LAssetFilesLibrary::CheckFits(FStringView Folder, const FAssetTypeDesc* Type, FStringView Text, FString& InOutKind)
{
    if (!LAssetFileLibrary::IsAssetPath(Folder))
    {
        return {};
    }
    if (Type == nullptr || !Type->bInTables)
    {
        return MakeError("A data table holds data assets, not a {}.", Type != nullptr ? Type->GetNoun() : FString("file of an unknown type"));
    }
    const FString Kind = FindKind(Type->Name, Text);
    if (Kind.IsEmpty())
    {
        return MakeError("A data asset without a data type cannot go into a table. Open it and choose what it holds first.");
    }
    InOutKind = InOutKind.IsEmpty() ? FindTableKind(Folder) : InOutKind;
    if (!InOutKind.IsEmpty() && InOutKind != Kind)
    {
        return MakeError("The table {} holds {}, not {}. Each table holds one data type, as its columns are the fields of it.",
            LPathLibrary::GetBaseFileName(Folder), InOutKind, Kind);
    }
    InOutKind = Kind;
    return {};
}

TResult<FCommandResult> LAssetFilesLibrary::MakeTable(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    // Of a folder, the data assets right in it; the table takes its place and its name
    const FString Asked = Arguments.GetArgumentOr("folder", "");
    if (Asked.IsEmpty() && Arguments.GetArgumentOr("asset", "").IsEmpty())
    {
        return MakeError("Say what goes into the table: --folder with a folder in Content, or --asset with the assets.");
    }
    TArray<FAssetEntry> Entries;
    FString Target;
    FString Emptied;
    if (!Asked.IsEmpty())
    {
        const TResult<FString> Folder = GetFolder(Arguments, Context);
        ENGINE_RETURN_IF_ERROR(Folder);
        if (!LFileSystemLibrary::IsDirectory(*Folder) || LPathLibrary::IsSame(*Folder, Context.Assets->GetContentDirectory()))
        {
            return MakeError("There is no folder {} whose data assets can go into a table.", Asked);
        }
        for (const FAssetEntry& Entry : Context.Assets->GetEntries())
        {
            const FAssetTypeDesc* const Type = Context.Assets->GetAssetTypes().FindDesc(Entry.Type);
            if (Type != nullptr && Type->bInTables && LPathLibrary::IsSame(LPathLibrary::GetDirectory(Entry.File), *Folder))
            {
                Entries.Add(Entry);
            }
        }
        Entries.Sort([](const FAssetEntry& A, const FAssetEntry& B) { return A.File < B.File; });
        Target = LAssetFileLibrary::GetPath(LPathLibrary::GetDirectory(*Folder), LPathLibrary::GetFileName(*Folder));
        Emptied = *Folder;
    }
    else
    {
        TResult<TArray<FAssetEntry>> Chosen = GetAssets(Arguments, Context, true);
        ENGINE_RETURN_IF_ERROR(Chosen);
        Entries = Chosen.StealValue();
        Target = LAssetFileLibrary::GetPath(LPathLibrary::GetDirectory(LAssetTablesLibrary::GetFile(Entries[0].File)), "Data Table");
    }
    if (Entries.IsEmpty())
    {
        return MakeError("There is no data asset right in {}.", Asked);
    }
    if (const FString Name = Arguments.GetArgumentOr("name", ""); !Name.IsEmpty())
    {
        ENGINE_RETURN_IF_ERROR(LAssetCommandsLibrary::CheckName(Name, "a table"));
        Target = LAssetFileLibrary::GetPath(LPathLibrary::GetDirectory(Target), Name);
    }
    FString Kind;
    for (const FAssetEntry& Entry : Entries)
    {
        const TResult<FString> Text = LAssetFileLibrary::LoadText(Entry.File);
        ENGINE_RETURN_IF_ERROR(Text);
        ENGINE_RETURN_IF_ERROR(CheckFits(Target, Context.Assets->GetAssetTypes().FindDesc(Entry.Type), *Text, Kind));
    }

    // The table, then its rows, as one step to undo
    TArray<FAssetMove> Moves;
    FAssetMove Made;
    Made.Type = EAssetMoveType::File;
    Made.After = MFreePaths().Take(LPathLibrary::GetDirectory(Target), LPathLibrary::GetBaseFileName(Target), FString::Format(".{}", LAssetFileLibrary::Extension));
    Target = Made.After;
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Make(Moves, MoveTemp(Made), Context));
    const TResult<FAssetMeta> Meta = LAssetFileLibrary::Create(Target, FAssetsAssetTypes::DataTable.GetText(), "");
    if (Meta.IsError())
    {
        return LAssetMovesLibrary::Fail(Meta.GetError(), Context);
    }
    MFreePaths Paths;
    TArray<FAssetMove> Rows;
    for (const FAssetEntry& Entry : Entries)
    {
        FAssetMove& Move = Rows.Emplace();
        Move.Type = EAssetMoveType::File;
        Move.Before = Entry.File;
        Move.After = Paths.Take(Target, LPathLibrary::GetBaseFileName(Entry.File), LPathLibrary::GetDottedExtension(Entry.File));
    }
    if (const TResult<void> Moved = LAssetMovesLibrary::MakeAll(Moves, Rows, Context); Moved.IsError())
    {
        return LAssetMovesLibrary::Fail(Moved.GetError(), Context);
    }
    if (!Emptied.IsEmpty() && LFileSystemLibrary::IsDirectoryEmpty(Emptied))
    {
        if (const TResult<void> Gone = LAssetMovesLibrary::Make(Moves, LAssetMovesLibrary::MakeDelete(Emptied, EAssetMoveType::Folder, Context, Paths), Context); Gone.IsError())
        {
            return LAssetMovesLibrary::Fail(Gone.GetError(), Context);
        }
    }
    const FString Shown = LPathLibrary::GetBaseFileName(Target);
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Finish(FString::Format("Make Table {}", Shown), MoveTemp(Moves), Meta->Id, Context));
    FCommandResult Result(FString::Format("Made the table {} with {}.", Shown, FString::FormatCount(Entries.Num(), "row", "rows")));
    Result.Asset = Meta->Id.Guid;
    return Result;
}

TResult<FCommandResult> LAssetFilesLibrary::SplitTable(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FAssetEntry> Table = Context.Assets->Resolve(Arguments.GetArgument("asset"), FAssetsAssetTypes::DataTable);
    ENGINE_RETURN_IF_ERROR(Table);
    ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Table));
    const FString Name = MAssetRegistry::GetDisplayName(*Table);
    const TArray<FAssetEntry> Rows = Context.Assets->GetRows(*Table);
    if (Rows.IsEmpty())
    {
        return MakeError("{} has no rows to make files of.", Name);
    }

    // What points at a row keeps its id, but what points at the table itself would break
    const TArray<FAssetEntry> Whole = {*Table};
    ENGINE_RETURN_IF_ERROR(CheckReferences(Whole, Arguments, Context));
    MFreePaths Paths;
    const FString Folder = Paths.Take(LPathLibrary::GetDirectory(Table->File), Name, "");
    TArray<FAssetMove> Moves;

    // The folder is a part of the change, so that undo takes it away too
    FAssetMove Made;
    Made.Type = EAssetMoveType::Folder;
    Made.After = Folder;
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Make(Moves, MoveTemp(Made), Context));
    if (const TResult<void> Created = LFileSystemLibrary::CreateDirectories(Folder); Created.IsError())
    {
        return LAssetMovesLibrary::Fail(Created.GetError(), Context);
    }
    TArray<FAssetMove> Files;
    for (const FAssetEntry& Row : Rows)
    {
        FAssetMove& Move = Files.Emplace();
        Move.Type = EAssetMoveType::File;
        Move.Before = Row.File;
        Move.After = LPathLibrary::Combine(Folder, LPathLibrary::GetFileName(Row.File));
    }
    if (const TResult<void> Moved = LAssetMovesLibrary::MakeAll(Moves, Files, Context); Moved.IsError())
    {
        return LAssetMovesLibrary::Fail(Moved.GetError(), Context);
    }
    if (const TResult<void> Gone = LAssetMovesLibrary::Make(Moves, LAssetMovesLibrary::MakeDelete(Table->File, EAssetMoveType::File, Context, Paths), Context); Gone.IsError())
    {
        return LAssetMovesLibrary::Fail(Gone.GetError(), Context);
    }
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Finish(FString::Format("Split {}", Name), MoveTemp(Moves), Rows[0].Id, Context));
    FCommandResult Result(FString::Format("Made {} of the rows of {}.", FString::FormatCount(Rows.Num(), "file", "files"), Name));
    Result.Asset = Rows[0].Id.Guid;
    return Result;
}

TResult<FCommandResult> LAssetFilesLibrary::Move(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<TArray<FAssetEntry>> Entries = GetAssets(Arguments, Context, true);
    ENGINE_RETURN_IF_ERROR(Entries);
    const TResult<FString> Target = GetFolder(Arguments, Context);
    ENGINE_RETURN_IF_ERROR(Target);
    TArray<FAssetMove> Moves;
    FString Kind;
    for (const FAssetEntry& Entry : *Entries)
    {
        if (LAssetFileLibrary::IsAssetPath(*Target))
        {
            const TResult<FString> Text = LAssetFileLibrary::LoadText(Entry.File);
            ENGINE_RETURN_IF_ERROR(Text);
            ENGINE_RETURN_IF_ERROR(CheckFits(*Target, Context.Assets->GetAssetTypes().FindDesc(Entry.Type), *Text, Kind));
        }
        FAssetMove Move;
        Move.Type = EAssetMoveType::File;
        Move.Before = Entry.File;
        Move.After = LPathLibrary::Combine(*Target, LPathLibrary::GetFileName(Entry.File));

        // Of several, the ones in the folder already stay
        if (LPathLibrary::Normalize(Move.After) != LPathLibrary::Normalize(Move.Before))
        {
            Moves.Add(MoveTemp(Move));
        }
    }
    const FString Name = Describe(*Entries);
    if (Moves.IsEmpty())
    {
        return FCommandResult(FString::Format("{} {} in that folder already.", Name, Entries->Num() == 1 ? "is" : "are"));
    }
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Run(FString::Format("Move {}", Name), MoveTemp(Moves), (*Entries)[0].Id, Context));
    const FString Folder = *LAssetCommandsLibrary::CheckFolder(Arguments.GetArgumentOr("folder", ""), *Context.Assets);
    return FCommandResult(FString::Format("Moved {} to {}.", Name, Folder.IsEmpty() ? FString("Content") : Folder));
}

TResult<FCommandResult> LAssetFilesLibrary::Delete(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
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
        Moves.Add(LAssetMovesLibrary::MakeDelete(Entry.File, EAssetMoveType::File, Context, Paths));
        const FString Owned = GetOwnFolder(Entry, Context);
        if (!Owned.IsEmpty() && LFileSystemLibrary::IsDirectory(Owned))
        {
            Moves.Add(LAssetMovesLibrary::MakeDelete(Owned, EAssetMoveType::Folder, Context, Paths));
        }
    }
    const FString Name = Describe(*Entries);
    ENGINE_RETURN_IF_ERROR(LAssetMovesLibrary::Run(FString::Format("Delete {}", Name), MoveTemp(Moves), (*Entries)[0].Id, Context));
    return FCommandResult(FString::Format("Deleted {}: {} in Saved/Deleted.{}", Name,
        Entries->Num() == 1 ? "its file is" : "their files are", *Broken));
}

FString LAssetFilesLibrary::GetOwnFolder(const FAssetEntry& Entry, const FAuthoringCommandContext& Context)
{
    return LSceneLibrary::HoldsObjects(Entry.Type) ? LPathLibrary::GetDirectory(LSceneLibrary::GetEntitiesDirectory(*Context.Assets, Entry)) : FString();
}

template <typename PlaceType>
FString LAssetFilesLibrary::List(const TArray<PlaceType>& Places, FString PlaceType::*Where, FString PlaceType::*What)
{
    TArray<FString> Lines;
    for (int32 Index = 0; Index < LMathLibrary::Min(Places.Num(), MaxListedPlaces); ++Index)
    {
        Lines.Add(FString::Format("{} ({})", Places[Index].*Where, Places[Index].*What));
    }
    return FString::Join(Lines, ", ") + (Places.Num() > MaxListedPlaces ? ", ..." : "");
}

TResult<FString> LAssetFilesLibrary::CheckReferences(
    const TArray<FAssetEntry>& Entries, const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    // What goes away together does not hold on to itself, and a table takes its rows along
    TArray<FAssetId> Ids;
    for (const FAssetEntry& Entry : Entries)
    {
        Ids.Add(Entry.Id);
        for (const FAssetEntry& Row : Entry.Type == FAssetsAssetTypes::DataTable ? Context.Assets->GetRows(Entry) : TArray<FAssetEntry>())
        {
            Ids.AddUnique(Row.Id);
        }
    }

    // A wrong answer here would break something, so the files are read again
    FAuthoringCommandContext Fresh = Context;
    Fresh.Mentions = nullptr;
    const FAssetUsers Users = LAssetCommandsLibrary::FindUsers(Ids, Fresh);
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

FString LAssetFilesLibrary::Describe(const TArray<FAssetEntry>& Entries)
{
    return Entries.Num() == 1 ? MAssetRegistry::GetDisplayName(Entries[0]) : FString::Format("{} assets", Entries.Num());
}

TResult<TArray<FAssetEntry>> LAssetFilesLibrary::GetAssets(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context, bool bChanges)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("The project has no assets.");
    }

    // A name may hold a comma, so the whole text is tried first, but not when it begins with an id
    const FString& Text = Arguments.GetArgument("asset");
    TArray<FString> Names = {Text};
    if (Text.Contains(","))
    {
        TArray<FString> Parts = Text.Split(",", true);
        const bool bIds = !Parts.IsEmpty() && FAssetId::Parse(Parts[0].TrimStartAndEnd()).IsSet();
        if (bIds || Context.Assets->Resolve(Text).IsError())
        {
            Names = MoveTemp(Parts);
        }
    }
    TSet<FAssetId> Added;
    TArray<FAssetEntry> Entries;
    for (const FString& Name : Names)
    {
        const TResult<FAssetEntry> Entry = Context.Assets->Resolve(Name.TrimStartAndEnd());
        ENGINE_RETURN_IF_ERROR(Entry);
        if (bChanges)
        {
            ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
        }
        if (!Added.Contains(Entry->Id))
        {
            Added.Add(Entry->Id);
            Entries.Add(*Entry);
        }
    }

    // A row goes where its table goes, so it is not named apart
    Entries.RemoveAll([&Context, &Added](const FAssetEntry& Entry)
    {
        const FAssetEntry* const Table = Context.Assets->FindTable(Entry);
        return Table != nullptr && Added.Contains(Table->Id);
    });
    return Entries;
}

TResult<FString> LAssetFilesLibrary::GetFolder(const FCommandArguments& Arguments, const FAuthoringCommandContext& Context)
{
    const TResult<FString> Folder =
        LAssetCommandsLibrary::CheckFolder(Arguments.GetArgumentOr("folder", ""), *Context.Assets);
    ENGINE_RETURN_IF_ERROR(Folder);
    const FString Content(Context.Assets->GetContentDirectory());
    if (Folder->IsEmpty())
    {
        return Content;
    }

    // A table takes assets like a folder of its name does
    const FString Path = LPathLibrary::Combine(Content, *Folder);
    const FString Table = LAssetFileLibrary::IsAssetPath(Path) ? Path : LAssetFileLibrary::GetPath(LPathLibrary::GetDirectory(Path), LPathLibrary::GetFileName(Path));
    if (!LFileSystemLibrary::IsDirectory(Path) && LFileSystemLibrary::IsFile(Table))
    {
        const FAssetMeta Meta = LAssetFileLibrary::LoadMetaOf(Table);
        return FName::FromRuntime(Meta.Type) == FAssetsAssetTypes::DataTable ? TResult<FString>(Table) : MakeError("Content/{} is an asset, not a folder.", *Folder);
    }
    return Path;
}

TResult<FAssetEntry> LAssetFilesLibrary::GetAsset(
    const FCommandArguments& Arguments, const FAuthoringCommandContext& Context, bool bChanges)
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

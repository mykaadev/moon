#include "Commands/Library/FAssetCommands.h"

#include "AssetImport/Library/FCook.h"
#include "Assets/Library/FCookedFile.h"
#include "FileSystem/Library/FFileSystem.h"
#include "FileSystem/Library/FPath.h"
#include "Jobs/MJobSystem.h"
#include "SceneEditing/MSceneDocument.h"
#include "Scenes/Library/FScene.h"
#include "World/MWorld.h"

static constexpr FLogCategory LogCook{"Cook"};

/** The bytes in a megabyte, for the cook's summary */
static constexpr double BytesPerMegabyte = 1048576.0;

/** The id of every command the assets register */
static constexpr FStringView CommandIds[] = {
    "asset.import", "asset.rename", "asset.duplicate", "asset.move", "asset.delete", "asset.cook"};

/** The mark between a scene and one of its objects in a reference's place */
static constexpr FStringView ObjectMark = " \xE2\x80\xBA ";

void FAssetCommands::Register(MCommands& Commands, const FAssetCommandContext& Context)
{
    const FCommandInput Asset{.Name = "asset",
        .Type = "asset id or path",
        .bRequired = true,
        .Description = "The asset's id, or its path in Content such as Sprites/Ship.png"};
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
        .Run = MCommands::Bind(&Import, Context)});
    Commands.Register({.Id = "asset.rename",
        .Title = "Rename Asset",
        .Category = "Asset",
        .Description = "Renames an asset's file, and its .meta file with it, so it keeps its id and every reference to "
                       "it.",
        .Inputs = {Asset,
            {.Name = "name",
                .Type = "FString",
                .bRequired = true,
                .Description = "The new name, without the extension"}},
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&Rename, Context)});
    Commands.Register({.Id = "asset.duplicate",
        .Title = "Duplicate Asset",
        .Category = "Asset",
        .Description = "Copies an asset beside it, named with _2 after it, with a new id.",
        .Inputs = {Asset},
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&Duplicate, Context)});
    Commands.Register({.Id = "asset.move",
        .Title = "Move Asset",
        .Category = "Asset",
        .Description = "Moves an asset to another folder of Content; it keeps its id and every reference to it.",
        .Inputs = {Asset, Folder},
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&Move, Context)});
    Commands.Register({.Id = "asset.delete",
        .Title = "Delete Asset",
        .Category = "Asset",
        .Description = "Moves an asset's files to the project's Saved/Deleted folder. Refuses while something points "
                       "at it, unless --force is given.",
        .Inputs = {Asset, {.Name = "force", .Type = "bool", .Description = "Delete even when references will break"}},
        .bDestructive = true,
        .CanRun = Context.CanEdit,
        .Run = MCommands::Bind(&Delete, Context)});
    Commands.Register({.Id = "asset.cook",
        .Title = "Cook Assets",
        .Category = "Asset",
        .Description = "Cooks one model, or every model of the project: reads each .glb as loading would and "
                       "compresses its images, so loads read the result instead. Models already cooked as they are "
                       "now are skipped.",
        .Inputs = {{.Name = "asset",
            .Type = "asset id or path",
            .Description = "The model's id, or its path in Content; left out, every model"}},
        .Run = MCommands::Bind(&Cook, Context)});
}

void FAssetCommands::Unregister(MCommands& Commands)
{
    for (const FStringView Id : CommandIds)
    {
        Commands.Unregister(Id);
    }
}

FString FAssetCommands::GetContentPath(const FAssetEntry& Entry, const MAssetRegistry& Assets)
{
    const FString Content = FPath::Normalize(Assets.GetContentDirectory());
    const FString Source = FPath::Normalize(Entry.SourcePath);
    return Source.StartsWith(Content) && Source.Len() > Content.Len() ? FString(Source.View().Mid(Content.Len() + 1))
                                                                      : Source;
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
    return Entry.Type == EAssetType::Scene && Context.Scene != nullptr && !Context.Scene->IsUntitled()
        && FPath::Normalize(Context.Scene->GetSceneFile()) == FPath::Normalize(Entry.SourcePath);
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
            const FString Header = FString(Trimmed).Replace("[", "").Replace("]", "");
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

TArray<FString> FAssetCommands::ReadTexts(const FAssetEntry& Entry, const FAssetCommandContext& Context)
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
    else if (IsFolderAsset(Entry.Type))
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
        const FString Path = GetContentPath(Entry, *Context.Assets);
        const FString Scene = IsFolderAsset(Entry.Type) ? FPath::GetDirectory(Path) : FString();
        for (const FString& Text : ReadTexts(Entry, Context))
        {
            for (const FTextReference& Found : FindInText(Text, IdText))
            {
                References.Add({Scene.IsEmpty() ? Path : FString::Format("{}{}{}", Scene, ObjectMark, Found.ObjectName),
                    Found.Field});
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
        for (const FTextReference& Found : FindInText(Text.GetValue(), IdText))
        {
            References.Add({FPath::GetFileName(Context.ProjectFile), Found.Field});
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
    const TArray<FString> Texts = ReadTexts(*Entry, Context);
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

TResult<FCommandResult> FAssetCommands::Cook(const MCommandArguments& Arguments, const FAssetCommandContext& Context)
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

TResult<TArray<FString>> FAssetCommands::GetModelsToCook(
    const MCommandArguments& Arguments, const FAssetCommandContext& Context)
{
    if (Context.Assets == nullptr)
    {
        return MakeError("There is no project, so there is nothing to cook.");
    }
    TArray<FString> Models;
    if (const FString* const Asset = Arguments.Find("asset"); Asset != nullptr && !Asset->IsEmpty())
    {
        const TResult<FAssetEntry> Entry = FindAsset(*Asset, *Context.Assets);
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

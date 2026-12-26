#include "CLI/Session/Objects/MCliSession.h"

#include "Application/Libraries/LApplicationCommandLineLibrary.h"
#include "Application/Types/FApplicationDesc.h"
#include "Authoring/AssetImport/Libraries/LAssetImporterLibrary.h"
#include "Authoring/Commands/Libraries/LAuthoringCommandsLibrary.h"
#include "Authoring/Commands/Libraries/LWorldCommandsLibrary.h"
#include "Authoring/Texts/Libraries/LTextCommandsLibrary.h"
#include "Core/Commands/Libraries/LCommandTablesLibrary.h"
#include "Core/FileSystem/Libraries/LPathLibrary.h"
#include "Core/Json/Libraries/LJsonWriterLibrary.h"
#include "Core/Misc/Libraries/LTerminalLibrary.h"
#include "World/Graphs/Registries/MGraphKindRegistry.h"
#include "World/Types/FWorldAssetTypes.h"

static constexpr FLogCategory LogCli = FLogCategory("CLI");

MCliSession::MCliSession(FStringView InContentDirectory, FStringView InProjectFile, bool bInJson)
    : ContentDirectory(InContentDirectory), ProjectFile(InProjectFile), bJson(bInJson)
{
}

TResult<void> MCliSession::Start()
{
    // The same order as a game's: modules register, assets are found, the session starts
    Modules = MModule::CreateLinked();
    MModule::RegisterAll(Modules, Registries);
    const MAssetTypeRegistry& AssetTypes = Registries.GetRegistry<MAssetTypeRegistry>();
    ENGINE_RETURN_IF_ERROR(LAssetImporterLibrary::ImportNewFiles(ContentDirectory, AssetTypes));
    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(ContentDirectory, AssetTypes, MModule::GetContentFolders(), &Jobs);
    ENGINE_RETURN_IF_ERROR(Registry);
    Assets = Registry.StealValue();
    Meshes = MakeUnique<MAssetLoader>(*Assets, nullptr);
    MComponentRegistry& Types = Registries.GetRegistry<MComponentRegistry>();
    Transactions = MakeUnique<MTransactions>(*World, Types);
    Commands.SetHistory(*Transactions);
    Session.Seed(*Assets);
    Session.Seed(Types);
    Session.Seed(Jobs);
    Prefabs = &Session.AddSubsystem<SPrefabLibrarySubsystem>(EFramePhase::BeforeRender);
    Session.Start();
    Scene = MakeUnique<MSceneDocument>(*Transactions, Types, ContentDirectory, Prefabs, &Jobs);
    LAuthoringCommandsLibrary::RegisterAll(Commands, MakeCommandContext());
    LTextCommandsLibrary::Register(Commands, MakeCommandContext());
    return {};
}

FAuthoringCommandContext MCliSession::MakeCommandContext()
{
    FAuthoringCommandContext Context;
    Context.GetScene = [this]() -> MSceneDocument&
    {
        return *Scene;
    };
    Context.Assets = Assets.Get();
    Context.Types = &Registries.GetRegistry<MComponentRegistry>();
    Context.GraphKinds = &Registries.GetRegistry<MGraphKindRegistry>();
    Context.Prefabs = Prefabs;
    Context.Meshes = Meshes.Get();
    Context.ProjectFile = ProjectFile;
    Context.OnFilesChanged = [this]()
    {
        Rescan();
    };
    Context.GetSelection = [this]()
    {
        return Selection;
    };
    Context.Select = [this](FEntity Entity)
    {
        Selection = Entity;
    };
    return Context;
}

void MCliSession::Rescan()
{
    (void)LAssetImporterLibrary::ImportNewFiles(ContentDirectory, Assets->GetAssetTypes());
    if (const TResult<void> Scanned = Assets->Rescan(); Scanned.IsError())
    {
        LLogLibrary::Warning(LogCli, "The content folder cannot be read again: {}", Scanned.GetError().Message);
    }
}

TResult<void> MCliSession::OpenScene(FApplicationDesc& Desc)
{
    // A command must never edit the project's startup scene when the requested scene is missing.
    if (Desc.CommandLine.HasFlag("Scene"))
    {
        const TOptional<FString> Requested = Desc.CommandLine.GetValue("Scene");
        if (!Requested.IsSet() || Requested->IsEmpty())
        {
            return MakeError("-Scene needs a scene name, path or id.");
        }
        const TResult<FAssetEntry> Entry = Assets->Resolve(*Requested, FWorldAssetTypes::Scene);
        if (Entry.IsError())
        {
            return MakeError("-Scene: {}", Entry.GetError().Message);
        }
        ENGINE_RETURN_IF_ERROR(MAssetRegistry::CheckCanChange(*Entry));
        ENGINE_RETURN_IF_ERROR(Scene->Open(Entry->File));
        Desc.StartupScene = Entry->Id;
        Desc.StartupSceneName.Clear();
        return {};
    }
    LApplicationCommandLineLibrary::ResolveStartupScene(Desc, *Assets);
    const FAssetEntry* const Entry = Desc.StartupScene.IsValid() ? Assets->FindAsset(Desc.StartupScene) : nullptr;
    if (Entry == nullptr || MAssetRegistry::CheckCanChange(*Entry).IsError())
    {
        // Without a startup scene that the project can change, the commands get an empty one
        Scene->New();
        return {};
    }
    ENGINE_RETURN_IF_ERROR(Scene->Open(Entry->File));
    return {};
}

bool MCliSession::Run(FStringView Line)
{
    const FStringView Trimmed = Line.TrimStartAndEnd();
    if (Trimmed.IsEmpty() || Trimmed.StartsWith("#"))
    {
        return true;
    }
    if (Trimmed == "help" || Trimmed.StartsWith("help "))
    {
        Print(Trimmed, true, Help(Trimmed.Mid(4).TrimStartAndEnd()), FString());
        return true;
    }
    TResult<FCommandResult> Result = Commands.RunLine(Trimmed, EChangeSource::Tool);
    if (Result.IsOk() && Result->Later)
    {
        Result = MakeError("This command goes on over several frames, which only an open editor has.");
    }
    if (Result.IsError())
    {
        Print(Trimmed, false, Result.GetError().Message, FString());
        return false;
    }
    const FEntity Entity = LWorldCommandsLibrary::GetResultEntity(MTransactions::FromCommands(Commands).GetWorld(), *Result);
    const FString Name = Entity.IsValid() ? FString(Entity.GetName()) : FString();
    if (bJson)
    {
        Print(Trimmed, true, Result->Message, Name, Result->Table.IsSet() ? LCommandTablesLibrary::GetJson(*Result->Table) : TArray<FJsonField>());
        return true;
    }
    Print(Trimmed, true, LCommandTablesLibrary::GetText(*Result), Name);
    return true;
}

FString MCliSession::Help(FStringView Id) const
{
    if (!Id.IsEmpty())
    {
        const FCommandDesc* const Command = Commands.FindCommand(Id);
        if (Command == nullptr)
        {
            return FString::Format("There is no command '{}'. \"help\" lists them.", Id);
        }
        TArray<FString> Lines = {MCommandRegistry::GetUsage(*Command),
            FString::Format("{} \xE2\x80\x94 {}", Command->Title, Command->Description)};
        for (const FCommandInput& Input : Command->Inputs)
        {
            Lines.Add(FString::Format("  --{}  {}{}", Input.Name, Input.Type,
                Input.Description.IsEmpty() ? FString() : FString::Format(": {}", Input.Description)));
        }
        Lines.Add(Command->bUndoable ? FString("Undoable.") : FString("Not undoable."));
        return FString::Join(Lines, "\n");
    }
    TArray<FString> Lines;
    FString Category;
    TArray<FCommandDesc> Sorted = Commands.GetCommands();
    Sorted.Sort(
        [](const FCommandDesc& Left, const FCommandDesc& Right)
    {
        return Left.Category != Right.Category ? Left.Category < Right.Category : Left.Id < Right.Id;
    });
    for (const FCommandDesc& Command : Sorted)
    {
        if (Command.Category != Category)
        {
            Category = Command.Category;
            Lines.Add(FString::Format("{}:", Category));
        }
        Lines.Add(FString::Format("  {:<22} {}", Command.Id, Command.Title));
    }
    Lines.Add("\"help <command>\" describes one.");
    return FString::Join(Lines, "\n");
}

void MCliSession::Print(FStringView Line, bool bOk, FStringView Message, FStringView Entity, TArray<FJsonField> List) const
{
    if (bJson)
    {
        TArray<FJsonField> Fields = {{"command", LJsonWriterLibrary::String(Line)}, {"ok", LJsonWriterLibrary::Bool(bOk)}, {"message", LJsonWriterLibrary::String(Message)}};
        if (!Entity.IsEmpty())
        {
            Fields.Add(FJsonField("entity", LJsonWriterLibrary::String(Entity)));
        }
        Fields.Append(MoveTemp(List));
        LTerminalLibrary::WriteLine(LJsonWriterLibrary::Object(Fields));
        return;
    }
    LTerminalLibrary::WriteLine(bOk ? FString(Message) : FString::Format("error: {}", Message), !bOk);
}

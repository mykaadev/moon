#include "Session/MCliSession.h"

#include "AssetImport/Library/FAssetImporter.h"
#include "Commands/Library/FAssetCommands.h"
#include "Commands/Library/FPrefabCommands.h"
#include "Commands/Library/FWorldCommands.h"
#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FTerminal.h"
#include "Modules/MModule.h"
#include "SceneEditing/Library/FSceneCommands.h"
#include "Json/Library/FJsonWriter.h"

static constexpr FLogCategory LogCli{"CLI"};

MCliSession::MCliSession(FStringView InContentDirectory, FStringView InProjectFile, bool bInJson)
    : ContentDirectory(InContentDirectory), ProjectFile(InProjectFile), bJson(bInJson)
{
}

TResult<void> MCliSession::Start()
{
    if (const TResult<int32> Imported = FAssetImporter::ImportNewFiles(ContentDirectory); Imported.IsError())
    {
        return Imported.GetError();
    }
    TResult<TUniquePtr<MAssetRegistry>> Registry = MAssetRegistry::Create(ContentDirectory);
    if (Registry.IsError())
    {
        return Registry.GetError();
    }
    Assets = Registry.StealValue();
    Meshes = MakeUnique<MAssetLoader>(*Assets, nullptr);
    MModule::RegisterAllTypes(MModule::CreateLinked(), Types);
    Prefabs = MakeUnique<MPrefabLibrary>(*Assets, Types);
    Scene = MakeUnique<MSceneDocument>(Transactions, Types, ContentDirectory, Prefabs.Get());

    // The same commands as the editor's; a command without --entity uses the last entity made or named
    const auto Rescan = [this]()
    {
        (void)FAssetImporter::ImportNewFiles(ContentDirectory);
        if (const TResult<void> Scanned = Assets->Rescan(); Scanned.IsError())
        {
            FLog::Warning(LogCli, "The content folder cannot be read again: {}", Scanned.GetError().Message);
        }
    };
    const auto Select = [this](MEntity Entity)
    {
        Selection = Entity;
    };
    FWorldCommands::Register(Commands,
        {
            .Types = &Types,
            .Prefabs = Prefabs.Get(),
            .Meshes = Meshes.Get(),
            .GetSelection = [this]()
            { return Selection; },
            .Select = Select,
        });
    FSceneCommands::Register(Commands, {.GetScene = [this]() -> MSceneDocument&
                                           { return *Scene; },
                                           .OnSceneAdded = Rescan});
    FAssetCommands::Register(Commands, {.Assets = Assets.Get(), .Scene = Scene.Get(), .Types = &Types, .ProjectFile = ProjectFile, .OnChanged = Rescan});
    FPrefabCommands::Register(Commands, {.Prefabs = Prefabs.Get(), .Assets = Assets.Get(), .Types = &Types, .OnChanged = Rescan, .Select = Select});
    return {};
}

TResult<void> MCliSession::OpenScene(FStringView Reference, FAssetId StartupScene)
{
    FString Wanted(Reference);
    if (Wanted.IsEmpty() && StartupScene.IsValid())
    {
        if (const FAssetEntry* const Entry = Assets->Find(StartupScene))
        {
            Wanted = FPath::GetDirectory(FAssetCommands::GetContentPath(*Entry, *Assets));
        }
    }
    if (Wanted.IsEmpty())
    {
        Scene->New();
        return {};
    }
    if (const TResult<int32> Opened = Scene->Open(Wanted); Opened.IsError())
    {
        return Opened.GetError();
    }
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
    const TResult<FCommandResult> Result = Commands.RunLine(Trimmed, EChangeSource::Tool);
    if (Result.IsError())
    {
        Print(Trimmed, false, Result.GetError().Message, FString());
        return false;
    }
    Print(Trimmed, true, Result->Message, Result->Entity.IsValid() ? FString(Result->Entity.GetName()) : FString());
    return true;
}

FString MCliSession::Help(FStringView Id) const
{
    if (!Id.IsEmpty())
    {
        const FCommandDesc* const Command = Commands.Find(Id);
        if (Command == nullptr)
        {
            return FString::Format("There is no command '{}'. \"help\" lists them.", Id);
        }
        TArray<FString> Lines{FString::Format("{} \xE2\x80\x94 {}", Command->Id, Command->Title), Command->Description};
        for (const FCommandInput& Input : Command->Inputs)
        {
            Lines.Add(FString::Format("  --{}{}  {}{}", Input.Name, Input.bRequired ? " (required)" : "", Input.Type, Input.Description.IsEmpty() ? FString() : FString::Format(": {}", Input.Description)));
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

void MCliSession::Print(FStringView Line, bool bOk, FStringView Message, FStringView Entity) const
{
    if (bJson)
    {
        TArray<FJsonField> Fields = {{"command", FJsonWriter::String(Line)}, {"ok", FJsonWriter::Bool(bOk)}, {"message", FJsonWriter::String(Message)}};
        if (!Entity.IsEmpty())
        {
            Fields.Add({"entity", FJsonWriter::String(Entity)});
        }
        FTerminal::WriteLine(FJsonWriter::Object(Fields));
        return;
    }
    FTerminal::WriteLine(bOk ? FString(Message) : FString::Format("error: {}", Message), !bOk);
}

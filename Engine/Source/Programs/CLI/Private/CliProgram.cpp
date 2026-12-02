#include "CliProgram.h"
#include "Physics2D/MPhysics2D.h"

#include "Commands/Library/FAssetCommands.h"
#include "Assets/Library/FAssetImporter.h"
#include "Assets/MAssetRegistry.h"
#include "Commands/MCommands.h"
#include "FileSystem/Library/FPath.h"
#include "Scenes/MSceneDocument.h"
#include "Commands/Library/FPrefabCommands.h"
#include "Projects/Data/FProjectDescriptor.h"
#include "Transactions/MTransactions.h"
#include "Components/MComponentRegistry.h"
#include "Prefabs/MPrefabLibrary.h"
#include "Commands/Library/FWorldCommands.h"

#include <cstdio>
#include <iostream>
#include <string>

static constexpr FLogCategory LogCli{"CLI"};

// What a CLI run works on: the project's assets and components, the open scene, and the
// registry of commands, as the editor has them, without a window
class FCliSession final
{
public: // Functions
    /** A session on the project whose content is in ContentDirectory and whose file is ProjectFile; bJson writes results as JSON */
    FCliSession(FStringView InContentDirectory, FStringView InProjectFile, bool bInJson)
        : ContentDirectory(InContentDirectory), ProjectFile(InProjectFile), bJson(bInJson)
    {
    }

    FCliSession(const FCliSession&) = delete;
    FCliSession& operator=(const FCliSession&) = delete;

    /** Finds the assets, makes the registries, registers the components and the commands */
    TResult<void> Start(FRegisterComponentsFunction RegisterComponents)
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
        MPhysics2D::RegisterComponents(Types);
        RegisterComponents(Types);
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
                .GetSelection = [this]() { return Selection; },
                .Select = Select,
            });
        FSceneCommands::Register(Commands, *Scene, {}, Rescan);
        FAssetCommands::Register(Commands, {.Assets = Assets.Get(), .Scene = Scene.Get(), .Types = &Types, .ProjectFile = ProjectFile, .OnChanged = Rescan});
        FPrefabCommands::Register(Commands, {.Prefabs = Prefabs.Get(), .Assets = Assets.Get(), .Types = &Types, .OnChanged = Rescan, .Select = Select});
        return {};
    }

    /** Opens the scene Reference, or the startup scene StartupScene when it is empty, or a new scene when there is neither */
    TResult<void> OpenScene(FStringView Reference, FAssetId StartupScene)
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

    /** Runs one command line; prints its result. True when it worked */
    bool Run(FStringView Line)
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

    /** The open scene */
    [[nodiscard]] MSceneDocument& GetScene() const { return *Scene; }

private:
    /** Every command by category, or one command's inputs */
    [[nodiscard]] FString Help(FStringView Id) const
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

    /** Text as a JSON string, with quotes */
    [[nodiscard]] static FString Quote(FStringView Text)
    {
        FString Out("\"");
        for (int32 Index = 0; Index < Text.Len(); ++Index)
        {
            const char Character = Text[Index];
            switch (Character)
            {
            case '"':
                Out.Append("\\\"");
                break;
            case '\\':
                Out.Append("\\\\");
                break;
            case '\n':
                Out.Append("\\n");
                break;
            case '\t':
                Out.Append("\\t");
                break;
            default:
                Out.Append(FStringView(&Character, 1));
                break;
            }
        }
        Out.Append("\"");
        return Out;
    }

    /** Prints a command's result: as text, errors on standard error, or as one JSON object per line */
    void Print(FStringView Line, bool bOk, FStringView Message, FStringView Entity) const
    {
        if (bJson)
        {
            const FString Json = FString::Format("{{\"command\":{},\"ok\":{},\"message\":{}{}}}", Quote(Line), bOk ? "true" : "false", Quote(Message), Entity.IsEmpty() ? FString() : FString::Format(",\"entity\":{}", Quote(Entity)));
            std::fprintf(stdout, "%s\n", Json.GetCStr());
            std::fflush(stdout);
            return;
        }
        std::FILE* const Stream = bOk ? stdout : stderr;
        std::fprintf(Stream, "%s%s\n", bOk ? "" : "error: ", FString(Message).GetCStr());
        std::fflush(Stream);
    }

private: // Variables
    /** The project's content folder and file */
    FString ContentDirectory;
    FString ProjectFile;

    /** True to write JSON */
    bool bJson = false;

    /** The world, its history and its commands */
    TUniquePtr<MWorld> World = MWorld::Create();
    MComponentRegistry Types;
    MTransactions Transactions{*World, Types};
    MCommands Commands{Transactions};

    /** The project's assets, its prefabs and the open scene */
    TUniquePtr<MAssetRegistry> Assets;
    TUniquePtr<MPrefabLibrary> Prefabs;
    TUniquePtr<MSceneDocument> Scene;

    /** The entity that commands use when --entity is left out */
    MEntity Selection;
};

int RunCliProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FRegisterComponentsFunction RegisterComponentsFunction)
{
    const MCommandLine CommandLine = MCommandLine::Parse(ArgumentCount, Arguments);

    // The log keeps to warnings and errors, so standard output holds only the results
    if (!CommandLine.HasFlag("Verbose"))
    {
        FLog::SetMinimumLevel(ELogLevel::Warning);
    }
    TResult<FApplicationDesc> Desc = MakeProjectApplicationDesc(CommandLine, ProjectName);
    if (Desc.IsError())
    {
        FLog::Error(LogCli, "{}", Desc.GetError().Message);
        return 1;
    }
    const FString ProjectFile = FPath::Combine(FPath::GetDirectory(FPath::Normalize(Desc->ContentDirectory)), FString::Format("{}.{}", ProjectName, FProjectDescriptor::FileExtension));

    FCliSession Session(Desc->ContentDirectory, ProjectFile, CommandLine.HasFlag("Json"));
    if (const TResult<void> Started = Session.Start(RegisterComponentsFunction); Started.IsError())
    {
        FLog::Error(LogCli, "{}", Started.GetError().Message);
        return 1;
    }
    if (const TResult<void> Opened = Session.OpenScene(CommandLine.GetValue("Scene").Get(FString()), Desc->StartupScene); Opened.IsError())
    {
        FLog::Error(LogCli, "{}", Opened.GetError().Message);
        return 1;
    }

    // The commands: each argument that is not an option, or each line of standard input
    bool bAllWorked = true;
    if (CommandLine.HasFlag("Session"))
    {
        std::string Line;
        while (std::getline(std::cin, Line))
        {
            const FStringView Typed = FStringView(Line.data(), static_cast<int32>(Line.size())).TrimStartAndEnd();
            if (Typed == "quit" || Typed == "exit")
            {
                break;
            }
            bAllWorked = Session.Run(Typed) && bAllWorked;
        }
    }
    else
    {
        for (int32 Index = 1; Index < ArgumentCount && bAllWorked; ++Index)
        {
            const FStringView Argument(Arguments[Index]);
            if (!Argument.StartsWith("-"))
            {
                bAllWorked = Session.Run(Argument);
            }
        }
    }

    // Changes left unsaved are saved with -Save, or named, so they are not lost by surprise
    MSceneDocument& Scene = Session.GetScene();
    if (CommandLine.HasFlag("Save") && Scene.GetUnsavedCount() > 0)
    {
        bAllWorked = Session.Run("file.saveAll") && bAllWorked;
    }
    else if (Scene.GetUnsavedCount() > 0)
    {
        FLog::Warning(LogCli, "{} {} of {} not saved: run file.saveAll, or add -Save.", Scene.GetUnsavedCount(), Scene.GetUnsavedCount() == 1 ? "change was" : "changes were", Scene.GetName());
    }
    return bAllWorked ? 0 : 1;
}

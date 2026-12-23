#include "CliProgram.h"

#include "Misc/Library/FTerminal.h"
#include "Project/Library/FGameProjectLocator.h"
#include "Session/MCliSession.h"

static constexpr FLogCategory LogCli = FLogCategory("CLI");

int RunCliProgram(int ArgumentCount, char** Arguments, FStringView ProjectName)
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
    const FString ProjectFile = FGameProjectLocator::FindProjectFile(CommandLine, ProjectName);

    MCliSession Session(Desc->ContentDirectory, ProjectFile, CommandLine.HasFlag("Json"));
    if (const TResult<void> Started = Session.Start(); Started.IsError())
    {
        FLog::Error(LogCli, "{}", Started.GetError().Message);
        return 1;
    }

    // Each argument that is not an option is a command
    TArray<FStringView> Commands;
    for (int32 Index = 1; Index < ArgumentCount; ++Index)
    {
        if (const FStringView Argument(Arguments[Index]); !Argument.StartsWith("-"))
        {
            Commands.Add(Argument);
        }
    }

    // Build & Run gives no command: the start has imported the new content files, and no scene is needed
    const bool bReadsLines = CommandLine.HasFlag("Session");
    if (Commands.IsEmpty() && !bReadsLines && !CommandLine.HasFlag("Scene"))
    {
        return 0;
    }
    if (const TResult<void> Opened = Session.OpenScene(*Desc); Opened.IsError())
    {
        FLog::Error(LogCli, "{}", Opened.GetError().Message);
        return 1;
    }

    bool bAllWorked = true;
    if (bReadsLines)
    {
        while (const TOptional<FString> Line = FTerminal::ReadLine())
        {
            const FStringView Typed = Line->View().TrimStartAndEnd();
            if (Typed == "quit" || Typed == "exit")
            {
                break;
            }
            bAllWorked = Session.Run(Typed) && bAllWorked;
        }
    }
    else
    {
        for (int32 Index = 0; Index < Commands.Num() && bAllWorked; ++Index)
        {
            bAllWorked = Session.Run(Commands[Index]);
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

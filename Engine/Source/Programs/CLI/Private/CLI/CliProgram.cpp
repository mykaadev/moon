#include "CLI/CliProgram.h"

#include "CLI/Mcp/Libraries/LMcpProgramLibrary.h"
#include "CLI/Session/Objects/MCliSession.h"
#include "Core/Misc/Libraries/LTerminalLibrary.h"
#include "Game/Project/Libraries/LGameProjectLocatorLibrary.h"

static constexpr FLogCategory LogCli = FLogCategory("CLI");

int RunCliProgram(int ArgumentCount, char** Arguments, FStringView ProjectName)
{
    const FCommandLine CommandLine = FCommandLine::FromMain(ArgumentCount, Arguments);

    // The log keeps to warnings and errors, so standard output holds only the results
    if (!CommandLine.HasFlag("Verbose"))
    {
        LLogLibrary::SetMinimumLevel(ELogLevel::Warning);
    }
    TResult<FApplicationDesc> Desc = MakeProjectApplicationDesc(CommandLine, ProjectName);
    if (Desc.IsError())
    {
        LLogLibrary::Error(LogCli, "{}", Desc.GetError().Message);
        return 1;
    }

    // An AI program asks the open editor, so nothing of the project opens here
    if (CommandLine.HasFlag("Mcp"))
    {
        LMcpProgramLibrary::Run(Desc->ContentDirectory);
        return 0;
    }
    const FString ProjectFile = LGameProjectLocatorLibrary::FindProjectFile(CommandLine, ProjectName);

    MCliSession Session(Desc->ContentDirectory, ProjectFile, CommandLine.HasFlag("Json"));
    if (const TResult<void> Started = Session.Start(); Started.IsError())
    {
        LLogLibrary::Error(LogCli, "{}", Started.GetError().Message);
        return 1;
    }

    // Each argument that is not an option is a command
    const TArray<FString>& Commands = CommandLine.GetWords();

    // Build & Run gives no command: the start has imported the new content files, and no scene is needed
    const bool bReadsLines = CommandLine.HasFlag("Session");
    if (Commands.IsEmpty() && !bReadsLines && !CommandLine.HasFlag("Scene"))
    {
        return 0;
    }
    if (const TResult<void> Opened = Session.OpenScene(*Desc); Opened.IsError())
    {
        LLogLibrary::Error(LogCli, "{}", Opened.GetError().Message);
        return 1;
    }

    bool bAllWorked = true;
    if (bReadsLines)
    {
        while (const TOptional<FString> Line = LTerminalLibrary::ReadLine())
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
        LLogLibrary::Warning(LogCli, "{} of {} not saved: run file.saveAll, or add -Save.",
            FString::FormatCount(Scene.GetUnsavedCount(), "change", "changes"), Scene.GetName());
    }
    return bAllWorked ? 0 : 1;
}

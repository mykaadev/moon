#include "CliProgram.h"

#include "FileSystem/Library/FPath.h"
#include "Misc/Library/FTerminal.h"
#include "Projects/Data/FProjectDescriptor.h"
#include "Session/MCliSession.h"

static constexpr FLogCategory LogCli{"CLI"};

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
    const FString ProjectFile = FPath::Combine(FPath::GetDirectory(FPath::Normalize(Desc->ContentDirectory)), FString::Format("{}.{}", ProjectName, FProjectDescriptor::FileExtension));

    MCliSession Session(Desc->ContentDirectory, ProjectFile, CommandLine.HasFlag("Json"));
    if (const TResult<void> Started = Session.Start(); Started.IsError())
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

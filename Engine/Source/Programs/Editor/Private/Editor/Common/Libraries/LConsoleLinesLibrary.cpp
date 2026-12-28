#include "Editor/Common/Libraries/LConsoleLinesLibrary.h"

#include "Application/Console/Objects/MConsole.h"
#include "Application/Objects/MApplication.h"
#include "Core/Commands/Registries/MCommandRegistry.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Core/Strings/Libraries/LTextSearchLibrary.h"
#include "Editor/Objects/MEditor.h"

void LConsoleLinesLibrary::RegisterCommands(MEditor& Editor, MCommandRegistry& Commands)
{
    FCommandDesc FindCommand("console.find", "Find Console Commands");
    FindCommand.Category = "Console";
    FindCommand.Description = "Lists the commands that the project and the engine have in the console beside the editor's own, such as those of a game's developers.";
    FindCommand.Inputs.Add(FCommandInput::MakeOptional("search", "text", "Words of the name or of what it does; left out: all"));
    FindCommand.bReadsOnly = true;
    FindCommand.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return Find(Editor, Arguments.GetArgumentOr("search", ""));
    };
    Commands.Register(MoveTemp(FindCommand));

    FCommandDesc RunCommand("console.run", "Run a Console Line");
    RunCommand.Category = "Console";
    RunCommand.Description = "Runs a line as if it was typed in the console, and says what it printed. It fails when the line fails. For a command of the project, or to read "
                             "and change a setting such as r.VSync.";
    RunCommand.Inputs.Add(FCommandInput::MakeRequired("line", "text", "The line, such as r.VSync false"));
    RunCommand.Run = [&Editor](const FCommandArguments& Arguments)
    {
        return Editor.GetApplication().GetConsole().Run(Arguments.GetArgument("line"));
    };
    Commands.Register(MoveTemp(RunCommand));
}

TResult<FCommandResult> LConsoleLinesLibrary::Find(MEditor& Editor, FStringView Search)
{
    FCommandTable Table;
    Table.Columns = {"Line", "What it does"};
    for (const FConsoleCommandDesc* const Command : Editor.GetApplication().GetConsole().GetCommands())
    {
        const bool bOwn = Editor.GetCommands().FindCommand(Command->Name) != nullptr;
        if (!bOwn && (Search.IsEmpty() || LTextSearchLibrary::Matches(Search, {Command->Name, Command->Description})))
        {
            Table.Rows.Add({Command->Arguments.IsEmpty() ? Command->Name : FString::Format("{} {}", Command->Name, Command->Arguments), Command->Description});
        }
    }
    if (Table.Rows.IsEmpty())
    {
        return MakeError("The console has no command with '{}'. Leave the search out to see all.", Search);
    }
    Table.Total = Table.Rows.Num();
    FCommandResult Result;
    Result.Table = MoveTemp(Table);
    return Result;
}

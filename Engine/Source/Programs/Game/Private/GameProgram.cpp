#include "GameProgram.h"

#include "Application/Application.h"
#include "Misc/CommandLine.h"

static constexpr FLogCategory LogGameProgram{"GameProgram"};

int RunGameProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction)
{
    const FCommandLine CommandLine = FCommandLine::Parse(ArgumentCount, Arguments);
    if (CommandLine.HasFlag("Verbose"))
    {
        FLog::SetMinimumLevel(ELogLevel::Verbose);
    }

    FApplicationDesc Desc;
    Desc.Title = FString(ProjectName);
    if (const TResult<void> Applied = Desc.ApplyCommandLine(CommandLine); Applied.IsError())
    {
        FLog::Error(LogGameProgram, "{}", Applied.GetError().Message);
        return 1;
    }

    const TResult<TUniquePtr<MApplication>> Application = MApplication::Create(Desc);
    if (Application.IsError())
    {
        FLog::Error(LogGameProgram, "{}", Application.GetError().Message);
        return 1;
    }

    // Declared after the application, so that it is destroyed first
    const TUniquePtr<MGame> Game = CreateGameFunction();
    ENGINE_CHECKF(Game.IsValid(), "CreateGame() returned nothing for the project '{}'.", ProjectName);

    return Application.GetValue()->Run(*Game);
}

#pragma once

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "CoreMinimal.h"

/** A function that creates the game of a project */
using FCreateGameFunction = TUniquePtr<MGame> (*)();

/** Makes the application settings of the program of project ProjectName */
[[nodiscard]] TResult<FApplicationDesc> MakeProjectApplicationDesc(const MCommandLine& CommandLine, FStringView ProjectName);

/** The entry point of a game executable; returns the process exit code */
int RunGameProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction);

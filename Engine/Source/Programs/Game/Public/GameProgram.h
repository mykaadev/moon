#pragma once

#include "Application/Game.h"
#include "CoreMinimal.h"

/** A function that creates the game of a project */
using FCreateGameFunction = TUniquePtr<MGame> (*)();

/**
 * The entry point of a game executable: parses the command line, opens the application
 * and runs the game. Returns the process exit code.
 *
 * The project file is <ProjectName>.project two folders above the executable. The assets
 * of the game are in the Content folder next to it.
 *
 * Command-line options:
 *   -Project=File        the project file, when the executable is not inside its project
 *   -Verbose             show verbose log messages
 *   -ExitAfterFrames=N   quit after N frames, for smoke tests and automation
 *   -Screenshot=File     with -ExitAfterFrames, save the last frame as a PNG image
 */
int RunGameProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction);

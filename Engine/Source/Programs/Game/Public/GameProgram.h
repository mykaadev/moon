#pragma once

#include "Application/MApplication.h"
#include "Application/MGame.h"
#include "CoreMinimal.h"

/** A function that creates the game of a project */
using FCreateGameFunction = TUniquePtr<MGame> (*)();

/** A function that registers the game's components, so tools and scenes know them */
using FRegisterComponentsFunction = void (*)(MComponentRegistry& Types);

/**
 * The application settings of a program that belongs to the project ProjectName, such as
 * its game or its editor: finds and reads the project file, points the content, settings
 * and startup data at the project, and applies the command line. -Verbose shows verbose
 * log messages from here on. Fails when the project file is missing or invalid
 */
[[nodiscard]] TResult<FApplicationDesc> MakeProjectApplicationDesc(const MCommandLine& CommandLine, FStringView ProjectName);

/**
 * The entry point of a game executable: parses the command line, opens the application,
 * registers the game's components, and runs the game, in the project's startup scene when it
 * has one. Returns the process exit code.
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
int RunGameProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction, FRegisterComponentsFunction RegisterComponentsFunction);

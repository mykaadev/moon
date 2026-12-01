#pragma once

#include "CoreMinimal.h"
#include "GameProgram.h"

/**
 * The entry point of a project's command-line tool, <Project>CLI: the editor's commands
 * without a window. It finds the project as the game does, registers the game's
 * components, opens a scene, and runs commands: the ones given on the command line, one
 * after the other, or one per line from standard input in a session. Results go to
 * standard output, errors to standard error. Returns 0 when every command worked, 1 at the
 * first one that failed.
 *
 *     MoonMinerCLI -Scene=Scenes/Moon "entity.create --name=Rock" "file.saveAll"
 *     MoonMinerCLI -Session -Json < commands.txt
 *
 * Command-line options:
 *   -Project=File   the project file, when the executable is not inside its project
 *   -Scene=Path     the scene to open, such as Scenes/Moon; without it, the startup scene
 *   -Session        read commands from standard input, one per line, until the end or "quit"
 *   -Json           write one JSON object per command, for tools and agents
 *   -Save           save the scene's changes at the end
 *   -Verbose        show the log, which is otherwise only warnings and errors
 *
 * "help" lists every command; "help <command>" describes one
 */
int RunCliProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FRegisterComponentsFunction RegisterComponentsFunction);

#pragma once

#include "CoreMinimal.h"
#include "GameProgram.h"

/**
 * The entry point of a project's editor executable, <Project>Editor: opens the editor, which
 * edits a world and plays the game that CreateGameFunction makes inside its viewport.
 * Returns the process exit code.
 *
 * It finds its project as a game does, and takes the same options: -Project, -Verbose,
 * -ExitAfterFrames, -Screenshot, -Layout and -ShowPanels. -Play starts the game at once.
 */
int RunEditorProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction);

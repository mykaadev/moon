#pragma once

#include "CoreMinimal.h"
#include "GameProgram.h"

/**
 * Runs a project's editor, <Project>Editor: finds the project as a game does and takes the same
 * options (-Project, -Verbose, -ExitAfterFrames, -Screenshot, -Layout, -ShowPanels), opens its
 * startup scene (or -Scene=...) to edit, and plays the game CreateGameFunction makes in the
 * viewport (-Play starts it at once). Returns the process exit code
 */
int RunEditorProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction);

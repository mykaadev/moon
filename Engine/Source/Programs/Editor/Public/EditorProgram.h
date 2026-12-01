#pragma once

#include "CoreMinimal.h"
#include "GameProgram.h"

/**
 * The entry point of a project's editor executable, <Project>Editor: registers the game's
 * components with RegisterComponentsFunction, then opens the editor, which edits a scene and
 * plays the game that CreateGameFunction makes inside its viewport. Returns the process exit
 * code.
 *
 * It finds its project as a game does, and takes the same options: -Project, -Verbose,
 * -ExitAfterFrames, -Screenshot, -Layout and -ShowPanels. -Scene=Scenes/Arena opens that scene
 * instead of the project's startup scene; -Play starts the game at once.
 */
int RunEditorProgram(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction, FRegisterComponentsFunction RegisterComponentsFunction);

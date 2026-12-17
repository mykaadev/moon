#pragma once

#include "CoreMinimal.h"
#include "GameProgram.h"

/** Runs a project's editor, <Project>Editor, and returns the process exit code */
int RunEditorShell(int ArgumentCount, char** Arguments, FStringView ProjectName, FCreateGameFunction CreateGameFunction);

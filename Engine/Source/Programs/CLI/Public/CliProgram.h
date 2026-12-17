#pragma once

#include "CoreMinimal.h"
#include "GameProgram.h"

/** The entry point of a project's command-line tool: the editor's commands without a window */
int RunCliProgram(int ArgumentCount, char** Arguments, FStringView ProjectName);

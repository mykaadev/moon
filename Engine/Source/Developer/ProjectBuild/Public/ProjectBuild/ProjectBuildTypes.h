#pragma once

#include "CoreMinimal.h"

// Where a project build task is
enum class EBuildState : uint8
{
    Building,
    Succeeded, // Built, with nothing to start
    Launched,
    Failed,
    Canceled,
};

// What a project build task starts once the build finishes
enum class EBuildTarget : uint8
{
    None,   // nothing: only the build
    Game,   // <Project>, the game
    Editor, // <Project>Editor, the project's editor
};

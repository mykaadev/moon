#pragma once

#include "Core/CoreMinimal.h"

// Where a project build task is
enum class EBuildState : uint8
{
    Building,
    Succeeded, // Built, with nothing to start
    Launched,
    Failed,
    Canceled,
};

// What a project build task does once the build finishes
enum class EBuildTarget : uint8
{
    None,   // nothing: only the build
    Game,   // <Project>, the game
    Editor, // <Project>Editor, the project's editor
    Share,  // nothing starts: the game for players becomes a folder and a zip to give away
    Tool,   // nothing starts: the build tool does something else, such as running tests
};

// How far a build got, from the build tool's newest "[step/steps]" line; both 0 before the first
struct FBuildSteps final
{
    /** The steps done */
    int32 Done = 0;

    /** The steps in all */
    int32 Total = 0;
};

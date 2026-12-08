#pragma once

#include "CoreMinimal.h"
#include "SceneEditing/Library/FSceneProblems.h"

// The edit world's problems as found last, read and written only by their library
struct FProblemsData final
{
    /** The problems found last */
    TArray<FSceneProblem> Problems;

    /** The world the problems were found in */
    const class MWorld* World = nullptr;

    /** The history's change count when the problems were found */
    uint64 ChangeCount = UINT64_MAX;

    /** The frame when the problems were found */
    uint64 Frame = 0;
};

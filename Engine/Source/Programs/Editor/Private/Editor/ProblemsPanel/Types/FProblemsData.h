#pragma once

#include "Authoring/SceneEditing/Libraries/LSceneProblemsLibrary.h"
#include "Authoring/SceneEditing/Types/FSceneKey.h"
#include "Core/CoreMinimal.h"

// The edit world's problems as found last, read and written only by their library
struct FProblemsData final
{
    /** The problems found last */
    TArray<FSceneProblem> Problems;

    /** What they were found in; unset before the first search */
    TOptional<FSceneKey> Key;
};

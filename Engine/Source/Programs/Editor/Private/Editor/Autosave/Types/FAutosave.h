#pragma once

#include "Authoring/SceneEditing/Types/FSceneBackup.h"
#include "Core/CoreMinimal.h"
#include "Editor/Restart/Types/FEditorSession.h"

// The safety copy of an editor's work: what was open, and the objects that were not saved
struct FAutosave final
{
    /** What the editor showed */
    MPROPERTY()
    FEditorSession Session;

    /** The documents with unsaved work */
    MPROPERTY()
    TArray<FSceneBackup> Documents;
};

#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"

// The ids of the editor's own panels. Layout files save them, so they never change
struct FEditorPanels final
{
    /** The viewport, which shows the open scene */
    static constexpr FName Viewport{"Scene.Viewport"};

    /** The Outliner, the entities of the open scene */
    static constexpr FName Outliner{"Scene.Outliner"};

    /** The Scenes panel, the scenes of the project */
    static constexpr FName Scenes{"Scene.Scenes"};

    /** The Details panel, the selection's properties */
    static constexpr FName Details{"Scene.Details"};

    /** The History panel, the undo history */
    static constexpr FName History{"Scene.History"};

    /** The Prefab Instances panel, the instances of the open prefab */
    static constexpr FName PrefabInstances{"Scene.PrefabInstances"};

    /** The Problems panel, the content checks' findings */
    static constexpr FName Problems{"Debug.Problems"};

    /** The Content Browser, the project's assets */
    static constexpr FName ContentBrowser{"Assets.ContentBrowser"};

    /** The Asset Viewer, which shows an asset that has no editor of its own */
    static constexpr FName AssetViewer{"Assets.Viewer"};

    /** The Project Settings window */
    static constexpr FName ProjectSettings{"Editor.ProjectSettings"};
};

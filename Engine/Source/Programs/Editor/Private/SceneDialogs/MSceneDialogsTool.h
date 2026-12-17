#pragma once

#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"
#include "SceneDialogs/Data/FSceneDialogsData.h"
#include "SceneDialogs/UI/SSceneDialogs.h"

// The editor's scene dialogs as a tool: it holds their state and draws the open one each frame
class MSceneDialogsTool final : public MEditorTool
{
    friend class FSceneDialogs;

public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.SceneDialogs");

    /** The scene dialogs of InEditor */
    explicit MSceneDialogsTool(class MEditor& InEditor);

    /** Draws the open dialog, each frame */
    void DrawOverlay() override;

private: // Variables
    /** The dialogs' state, written by their library */
    FSceneDialogsData Data;

    /** Draws the dialogs */
    SSceneDialogs Dialogs;
};

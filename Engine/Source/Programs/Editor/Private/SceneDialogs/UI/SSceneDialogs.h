#pragma once

#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"
#include "SceneDialogs/Data/FSceneDialogsData.h"

// The editor's scene dialogs: Open Scene, with a list of the project's scenes; Save Scene as,
// which asks for a name; and "Save changes before closing?", with Save All, Don't Save and Cancel
class SSceneDialogs final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId{"Editor.SceneDialogs"};

    /** The dialogs of InEditor */
    explicit SSceneDialogs(class MEditor& InEditor);

    /** Draws the open dialog, each frame */
    void DrawOverlay() override;

    /** The dialogs' state, written only by their library */
    [[nodiscard]] FSceneDialogsData& GetData() { return Data; }

private:
    /** Draws "Save changes before closing?" while it is open */
    void DrawSavePrompt();

    /** Draws Save Scene as while it is open */
    void DrawSaveAs();

    /** Draws Open Scene while it is open */
    void DrawOpen();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The dialogs' state */
    FSceneDialogsData Data;
};

#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Autosave/Types/FAutosaveData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The safety copies as a tool: it registers their commands and draws the question after a crash
class MAutosaveTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Autosave");

    /** The safety copies of InEditor */
    explicit MAutosaveTool(class MEditor& InEditor);

    /** Ends the copies */
    ~MAutosaveTool() override;

    /** Copies the unsaved work when it is time */
    void Update() override;

    /** Draws the question about the work that a crash left, while it is open */
    void DrawOverlay() override;

    /** Copies the unsaved work now, before something that could end the editor */
    void CopyBefore();

private:
    /** Registers file.autosave and file.restoreUnsaved */
    void RegisterCommands();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The state */
    FAutosaveData Data;
};

#pragma once

#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"
#include "PlayChanges/Data/FPlayChangesData.h"

// The values changed while the game plays as a tool: it makes the command play.keep, and offers the values after Stop
class MPlayChangesTool final : public MEditorTool
{
    friend class FPlayChanges;

public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.PlayChanges");

    /** The play changes of InEditor, none yet */
    explicit MPlayChangesTool(class MEditor& InEditor);

    /** Sees Play and Stop */
    void Update() override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The noted values */
    FPlayChangesData Data;
};

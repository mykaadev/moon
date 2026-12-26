#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/PlayChanges/Types/FPlayChangesData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The values changed while the game plays, as a tool offered after Stop
class MPlayChangesTool final : public MEditorTool
{
    friend class LPlayChangesLibrary;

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

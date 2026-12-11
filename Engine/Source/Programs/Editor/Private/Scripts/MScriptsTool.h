#pragma once

#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"
#include "Scripts/Data/FEditorScriptData.h"

// The editor's command files as a tool: it registers the script and capture commands and runs
// the file's next line each frame, after the background tasks advanced
class MScriptsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId{"Editor.Scripts"};

    /** The command files of InEditor */
    explicit MScriptsTool(class MEditor& InEditor);

    /** Runs the next line of the running file when it is ready */
    void Update() override;

    /** The command file that runs, written only by its library */
    [[nodiscard]] FEditorScriptData& GetData() { return Data; }

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The command file that runs */
    FEditorScriptData Data;
};

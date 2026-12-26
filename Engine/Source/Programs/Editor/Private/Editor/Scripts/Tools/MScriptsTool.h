#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Scripts/Types/FEditorScriptData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The editor's command files as a tool: it registers script and capture commands
class MScriptsTool final : public MEditorTool
{
    friend class LEditorScriptsLibrary;

public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Scripts");

    /** The command files of InEditor */
    explicit MScriptsTool(class MEditor& InEditor);

    /** Runs the next line of the running file when it is ready */
    void Update() override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The command file that runs */
    FEditorScriptData Data;
};

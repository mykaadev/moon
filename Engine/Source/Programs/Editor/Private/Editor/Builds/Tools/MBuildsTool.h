#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/Builds/Types/FEditorBuildData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The editor's project builds as a tool: it makes the build commands
class MBuildsTool final : public MEditorTool
{
    friend class LEditorBuildsLibrary;

public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Builds");

    /** The builds of InEditor's project */
    explicit MBuildsTool(class MEditor& InEditor);

    /** Stops the running build, and drops its task */
    ~MBuildsTool() override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The latest build and its errors */
    FEditorBuildData Data;
};

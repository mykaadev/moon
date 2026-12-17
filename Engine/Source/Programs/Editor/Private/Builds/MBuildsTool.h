#pragma once

#include "Builds/Data/FEditorBuildData.h"
#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"

// The editor's project builds as a tool: it makes the build setting and commands
class MBuildsTool final : public MEditorTool
{
    friend class FEditorBuilds;

public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.Builds");

    /** The builds of InEditor's project, offering every build configuration */
    explicit MBuildsTool(class MEditor& InEditor);

    /** Stops the running build, drops its task and removes the setting */
    ~MBuildsTool() override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The latest build, its configuration and its errors */
    FEditorBuildData Data;
};

#pragma once

#include "Builds/Data/FEditorBuildData.h"
#include "CoreMinimal.h"
#include "Panels/MEditorTool.h"

// The editor's builds of its project as a tool: it makes the editor.BuildConfiguration
// setting, and when it goes it stops the running build and removes the setting
class MBuildsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId{"Editor.Builds"};

    /** The builds of InEditor's project, offering every build configuration */
    explicit MBuildsTool(class MEditor& InEditor);

    /** Stops the running build, drops its task and removes the setting */
    ~MBuildsTool() override;

    /** The builds, written only by their library */
    [[nodiscard]] FEditorBuildData& GetData() { return Data; }

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The latest build, its configuration and its errors */
    FEditorBuildData Data;
};

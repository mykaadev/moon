#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/TestsPanel/Types/FTestsData.h"
#include "Editor/TestsPanel/Widgets/WTestsPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Tests panel: the tests in groups, how they went, and why one failed
class MTestsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its panel */
    static constexpr FName ToolId = FEditorPanels::Tests;

    /** The panel of InEditor */
    explicit MTestsTool(class MEditor& InEditor);

    /** Stops the tests that run */
    ~MTestsTool() override;

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The tests and the run */
    FTestsData Data;

    /** Draws the panel */
    WTestsPanelWidget Widget;
};

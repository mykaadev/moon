#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/SharedPropertiesPanel/Types/FSharedPropertiesData.h"
#include "Editor/SharedPropertiesPanel/Widgets/WSharedPropertiesPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// Shared Properties: a small window with the fields that the chosen assets share
class MSharedPropertiesTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its panel */
    static constexpr FName ToolId = FEditorPanels::SharedProperties;

    /** The panel of InEditor */
    explicit MSharedPropertiesTool(class MEditor& InEditor);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The assets and their values */
    FSharedPropertiesData Data;

    /** Draws the panel */
    WSharedPropertiesPanelWidget Widget;
};

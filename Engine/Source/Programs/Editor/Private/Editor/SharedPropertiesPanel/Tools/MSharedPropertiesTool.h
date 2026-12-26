#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/SharedPropertiesPanel/Types/FSharedPropertiesData.h"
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

private: // Functions
    /** Draws the panel */
    void Draw();

    /** How many assets, and how many of them have no fields */
    void DrawHeader() const;

    /** The fields of each group; a change saves once the value is let go */
    void DrawGroups();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The assets and their values */
    FSharedPropertiesData Data;
};

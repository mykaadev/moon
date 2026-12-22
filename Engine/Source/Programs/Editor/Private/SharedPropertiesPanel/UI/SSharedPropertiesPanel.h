#pragma once

#include "CoreMinimal.h"
#include "Panels/FEditorPanels.h"
#include "Panels/MEditorTool.h"
#include "SharedPropertiesPanel/Data/FSharedPropertiesData.h"

// Shared Properties: a small window with the fields that the chosen assets share
class SSharedPropertiesPanel final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its panel */
    static constexpr FName ToolId = FEditorPanels::SharedProperties;

    /** The panel of InEditor */
    explicit SSharedPropertiesPanel(class MEditor& InEditor);

    /** Reads the values again when their files changed */
    void Update() override;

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

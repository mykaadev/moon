#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ProjectSettingsPanel/Types/FProjectSettingsData.h"
#include "Editor/ProjectSettingsPanel/Widgets/WProjectSettingsPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Project Settings window (Editor.ProjectSettings): sections, settings and a search
class MProjectSettingsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::ProjectSettings;

    /** The settings window of InEditor */
    explicit MProjectSettingsTool(class MEditor& InEditor);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The window's state */
    FProjectSettingsData Data;

    /** Draws the panel */
    WProjectSettingsPanelWidget Widget;
};

#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/OutlinerPanel/Types/FOutlinerData.h"
#include "Editor/OutlinerPanel/Widgets/WOutlinerPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Outliner panel (Scene.Outliner): filters, search, a table and a right-click menu
class MOutlinerTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::Outliner;

    /** The Outliner of InEditor */
    explicit MOutlinerTool(class MEditor& InEditor);

private:
    /** Draws the Scenes panel: the project's scenes */
    void DrawScenes();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The Outliner's state */
    FOutlinerData Data;

    /** Draws the panel */
    WOutlinerPanelWidget Widget;
};

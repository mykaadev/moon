#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/ReferencesPanel/Types/FReferencesData.h"
#include "Editor/ReferencesPanel/Widgets/WReferencesPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Reference Viewer: an asset in the middle, what uses it on the left, what it uses on the right
class MReferencesTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its panel */
    static constexpr FName ToolId = FEditorPanels::References;

    /** The panel of InEditor */
    explicit MReferencesTool(class MEditor& InEditor);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The links and the graph */
    FReferencesData Data;

    /** Draws the panel */
    WReferencesPanelWidget Widget;
};

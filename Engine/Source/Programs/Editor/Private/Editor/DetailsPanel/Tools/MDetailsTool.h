#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/DetailsPanel/Types/FDetailsData.h"
#include "Editor/DetailsPanel/Widgets/WDetailsPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Details panel (Scene.Details): the selected entity's name, components and properties
class MDetailsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::Details;

    /** The details of InEditor */
    explicit MDetailsTool(class MEditor& InEditor);

    /** Opens the menu of components to add under Add, in the next frame */
    void OpenAddMenu();

private: // Variables
    /** Details' state */
    FDetailsData Data;

    /** Draws the panel */
    WDetailsPanelWidget Widget;
};

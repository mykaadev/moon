#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/PhysicsPanel/Widgets/WPhysicsPanelWidget.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

// The Physics panel (Debug.Physics): every body and what touches now, and the physics drawing
class MPhysicsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::Physics;

    /** A Physics panel for InEditor */
    explicit MPhysicsTool(class MEditor& InEditor);

private: // Variables
    /** Draws the panel */
    WPhysicsPanelWidget Widget;
};

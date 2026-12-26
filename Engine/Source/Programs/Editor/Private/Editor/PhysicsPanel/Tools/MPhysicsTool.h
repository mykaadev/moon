#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/PhysicsPanel/Types/FPhysicsPanelData.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "World/Types/FEntity.h"

// The Physics panel (Debug.Physics): every body and what touches now, and the physics drawing
class MPhysicsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id, the id of its main panel */
    static constexpr FName ToolId = FEditorPanels::Physics;

    /** A Physics panel for InEditor */
    explicit MPhysicsTool(class MEditor& InEditor);

private: // Functions
    /** Draws the panel */
    void Draw();

    /** Draws a chip for each kind of physics drawing, in its color */
    void DrawToggles();

    /** Draws the bodies; a click selects one */
    void DrawBodies(const struct FPhysicsPanelView& View);

    /** Draws the pairs that touch now; a click selects the first */
    void DrawContacts(const struct FPhysicsPanelView& View);

    /** Draws Entity's icon and name */
    void DrawName(FEntity Entity);

    /** Draws a row that selects Entity, and frames it on a double click */
    void DrawRow(FStringView Id, FEntity Entity);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What the panel keeps between frames */
    FPhysicsPanelData Data;
};

#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/PhysicsPanel/Types/FPhysicsPanelData.h"
#include "World/Types/FEntity.h"

// Draws the panel of MPhysicsTool
class WPhysicsPanelWidget final
{
public: // Functions
    /** Draws for MPhysicsTool */
    explicit WPhysicsPanelWidget(class MEditor& InEditor);

    /** Draws the panel */
    void Draw();

private: // Functions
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

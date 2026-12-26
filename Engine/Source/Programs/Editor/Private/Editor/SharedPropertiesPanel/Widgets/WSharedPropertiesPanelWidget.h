#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/SharedPropertiesPanel/Types/FSharedPropertiesData.h"

// Draws the panel of MSharedPropertiesTool
class WSharedPropertiesPanelWidget final
{
public: // Functions
    /** Draws for MSharedPropertiesTool, which holds what this refers to */
    WSharedPropertiesPanelWidget(class MEditor& InEditor, FSharedPropertiesData& InData);

    /** Draws the panel */
    void Draw();

private: // Functions
    /** How many assets, and how many of them have no fields */
    void DrawHeader() const;

    /** The fields of each group; a change saves once the value is let go */
    void DrawGroups();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The assets and their values */
    FSharedPropertiesData& Data;
};

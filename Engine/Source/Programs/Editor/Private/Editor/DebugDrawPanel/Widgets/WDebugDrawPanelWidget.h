#pragma once

#include "Core/CoreMinimal.h"

// Draws the panel of MDebugDrawTool
class WDebugDrawPanelWidget final
{
public: // Functions
    /** Draws for MDebugDrawTool */
    explicit WDebugDrawPanelWidget(class MEditor& InEditor);

    /** Draws the panel */
    void Draw();

private: // Functions
    /** Draws the kinds of the group Group that match the search; false when none does */
    bool DrawGroup(const class SDebugDrawSubsystem& Debug, FStringView Group);

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The text the kinds are filtered by */
    FString Search;
};

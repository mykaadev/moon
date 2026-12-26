#pragma once

#include "Core/CoreMinimal.h"
#include "McpEditor/AssistantPanel/Types/FAssistantData.h"
#include "McpEditor/Assistants/Objects/MAssistantHost.h"

// Draws the panel of MAssistantTool
class WAssistantPanelWidget final
{
public: // Functions
    /** Draws for MAssistantTool, which holds what this refers to */
    WAssistantPanelWidget(
        class IEditorContext& InEditor, FAssistantData& InData, const MAssistantHost& InHost, class MAssistantTool& InTool);

    /** Draws the panel */
    void Draw();

private: // Functions
    /** Draws the choice of what AI programs may do, and what it means */
    void DrawAccess();

    /** Draws the buttons that copy the setup */
    void DrawSetup();

    /** Draws what runs now, with a button that stops it */
    void DrawNow();

    /** Draws what was asked for, the newest first */
    void DrawCalls();

    /** Draws the row of the call at Index */
    void DrawCall(int32 Index);

    /** Draws the commands and the answer of the call at Index, with a button that takes back what it changed */
    void DrawOpenCall(const FAssistantCall& Call);

    /** True when the list shows Call under the chosen filter */
    [[nodiscard]] bool IsShown(const FAssistantCall& Call) const;

private: // Variables
    /** The editor */
    class IEditorContext& Editor;

    /** What the window knows */
    FAssistantData& Data;

    /** The pipe */
    const MAssistantHost& Host;

    /** The tool, which does what the panel asks */
    class MAssistantTool& Tool;

    /** The chosen filter of the list, as in its names */
    int32 Filter = 0;
};

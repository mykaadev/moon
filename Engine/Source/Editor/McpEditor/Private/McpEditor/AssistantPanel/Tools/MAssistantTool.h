#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "McpEditor/AssistantPanel/Types/FAssistantData.h"
#include "McpEditor/AssistantPanel/Widgets/WAssistantPanelWidget.h"
#include "McpEditor/Assistants/Objects/MAssistantHost.h"
#include "McpEditor/Assistants/Types/EAssistantAccess.h"
#include "McpEditor/Assistants/Types/FAssistantCall.h"

// The AI Assistants window: what AI programs may do in this project, how to connect one, and what they asked for
class MAssistantTool final : public MEditorTool
{
public: // Functions
    /** The id of the tool and of its panel. Layout files save it, so it never changes */
    static constexpr FName ToolId = FName("Editor.Assistants");

    /** Reads what the person chose for the project of InEditor */
    explicit MAssistantTool(class IEditorContext& InEditor);

    /** Goes on with what a program asked for */
    void Update() override;

    /** Draws a chip in the status bar while AI programs can connect, so nobody forgets it */
    void DrawStatusItem() override;

    /** Lets AI programs do what InAccess says, and keeps it */
    void SetAccess(EAssistantAccess InAccess);

    /** Ends what runs now, keeps it in the list and tells the program Reason */
    void StopWork(FStringView Reason);

private: // Functions
    /** Keeps Call in the list, with the time of day */
    void KeepCall(FAssistantCall Call);

private: // Variables
    /** The most calls that the list keeps */
    static constexpr int32 MaxCalls = 200;

    /** The editor */
    class IEditorContext& Editor;

    /** What the window knows */
    FAssistantData Data;

    /** True when the choice is not kept: it came from the command line, or a script runs the editor */
    bool bOnlyNow = false;

    /** The pipe */
    MAssistantHost Host;

    /** When the running request came, on the clock of FTransactionInfo::Time */
    double WorkTime = 0.0;

    /** When the last request was answered, or 0 */
    uint64 AnsweredAt = 0;

    /** Draws the panel */
    WAssistantPanelWidget Widget;
};

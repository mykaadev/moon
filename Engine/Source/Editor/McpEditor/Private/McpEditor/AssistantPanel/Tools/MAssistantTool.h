#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"
#include "McpEditor/Assistants/Objects/MAssistantHost.h"
#include "McpEditor/Assistants/Objects/MAssistantWork.h"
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

private: // Functions
    /** Draws the panel */
    void Draw();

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

    /** Lets AI programs do what InAccess says, and keeps it */
    void SetAccess(EAssistantAccess InAccess);

    /** Keeps Call in the list, with the time of day */
    void KeepCall(FAssistantCall Call);

    /** Ends what runs now, keeps it in the list and tells the program Reason */
    void StopWork(FStringView Reason);

    /** True when the list shows Call under the chosen filter */
    [[nodiscard]] bool IsShown(const FAssistantCall& Call) const;

private: // Variables
    /** The most calls that the list keeps */
    static constexpr int32 MaxCalls = 200;

    /** The editor */
    class IEditorContext& Editor;

    /** The content folder of the project */
    FString ContentDirectory;

    /** What AI programs may do */
    EAssistantAccess Access = EAssistantAccess::Off;

    /** True when the choice is not kept: it came from the command line, or a script runs the editor */
    bool bOnlyNow = false;

    /** The pipe */
    MAssistantHost Host;

    /** What a program asked for and still waits for, or null */
    TUniquePtr<MAssistantWork> Work;

    /** The undo steps that the running request made */
    TArray<double> UndoTimes;

    /** What was asked for, the oldest first */
    TArray<FAssistantCall> Calls;

    /** The call whose answer shows, or IndexNone */
    int32 OpenCall = IndexNone;

    /** The chosen filter of the list, as in its names */
    int32 Filter = 0;

    /** When the last request was answered, or 0 */
    uint64 AnsweredAt = 0;
};

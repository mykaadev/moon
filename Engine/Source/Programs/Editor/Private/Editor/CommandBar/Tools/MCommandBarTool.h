#pragma once

#include "Core/CoreMinimal.h"
#include "Editor/CommandBar/Objects/MEditorBarSource.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// Gives the engine's command bar the editor's commands and rows, and draws it in the top bar
class MCommandBarTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.CommandBar");

    /** The command bar tool of InEditor */
    explicit MCommandBarTool(class MEditor& InEditor);

    /** Takes the editor's rows and commands back from the bar */
    ~MCommandBarTool() override;

    /** Opens the bar with the search Query */
    void Open(FStringView Query = {});

    /** Draws the bar Width wide where the layout is */
    void DrawField(float Width);

    /** Remembers an asset that was opened, for the recent ones */
    void NoteOpened(FAssetId Id) { Source.NoteOpened(Id); }

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** The editor's rows */
    MEditorBarSource Source;
};

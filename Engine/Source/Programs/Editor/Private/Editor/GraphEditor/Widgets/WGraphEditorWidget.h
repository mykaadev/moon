#pragma once

#include "Authoring/Graphs/Types/FGraphPicture.h"
#include "Core/CoreMinimal.h"

// Draws the graph editor: a bar over the graph
class WGraphEditorWidget final
{
public: // Functions
    /** Draws InData for InEditor */
    WGraphEditorWidget(class MEditor& InEditor, struct FGraphEditorData& InData);

    /** Draws the bar and the graph, Size pixels big */
    void Draw(FVector2 Size);

private: // Functions
    /** Draws what modules add at the left, Size pixels big */
    void DrawPanes(FVector2 Size);

    /** Draws the bar and the graph beside the panes, Size pixels big */
    void DrawGraph(FVector2 Size);

    /** Draws the value of the property Field of a node, Width pixels wide. It shows Hint while it is empty */
    void DrawField(const struct FGraphNodeView& Node, FStringView Field, FStringView Hint, float Width);

    /** Draws the buttons, the way to the level that shows, and the find field */
    void DrawBar();

    /** Chooses the part with the next problem; what the problem is */
    [[nodiscard]] TResult<FString> ShowProblem();

    /** Draws the open menu and runs what is chosen in it */
    void DrawMenu();

    /** Runs the keys */
    void RunKeys();

private: // Variables
    /** The editor */
    class MEditor& Editor;

    /** What to draw */
    struct FGraphEditorData& Data;

    /** The picture of the graph, with what the panes light in it in this frame */
    FGraphPicture Shown;
};

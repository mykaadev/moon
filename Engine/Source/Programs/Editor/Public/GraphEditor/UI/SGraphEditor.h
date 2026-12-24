#pragma once

#include "CoreMinimal.h"

// Draws the graph editor: a bar over the graph
class SGraphEditor final
{
public: // Functions
    /** Draws InData for InEditor */
    SGraphEditor(class MEditor& InEditor, struct FGraphEditorData& InData);

    /** Draws the bar and the graph, Size pixels big */
    void Draw(FVector2 Size);

private: // Functions
    /** Draws the value of an input of a node, Width pixels wide */
    void DrawField(const struct FGraphNodeView& Node, const struct FGraphPinView& Pin, float Width);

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
};

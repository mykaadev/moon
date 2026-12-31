#pragma once

#include "Authoring/Graphs/Types/FGraphPicture.h"
#include "Core/CoreMinimal.h"

// What a module adds to the window of one kind of graph: a panel at its left, what is lit while something runs, and what can be
// dropped on it. MGraphPaneRegistry says how to make one, and each open window has its own
class MGraphPane
{
public: // Functions
    /** Virtual, so the window can destroy the pane that a module made */
    virtual ~MGraphPane() = default;

    MGraphPane(const MGraphPane&) = delete;
    MGraphPane& operator=(const MGraphPane&) = delete;

    /** Takes the graph as it is now. Runs when the window opens and after each change; Graph does not outlive the call */
    virtual void Read([[maybe_unused]] const class MGraph& Graph) {}

    /** Takes the ids of what is chosen in the graph. Runs in each frame before Update */
    virtual void Choose([[maybe_unused]] const TArray<FString>& Ids) {}

    /** Runs in each frame before the graph is drawn. Picture shows Level, the id of a group or a node, or empty for the top; what runs now can be lit in it */
    virtual void Update([[maybe_unused]] FGraphPicture& Picture, [[maybe_unused]] FStringView Level) {}

    /** Draws the panel, Size pixels big. It changes the graph through commands. One whose title is empty has no panel */
    virtual void Draw([[maybe_unused]] FVector2 Size) {}

    /** Draws the pictures that the panel shows, once a frame after the panels, such as a 3D preview; nothing by default */
    virtual void Render([[maybe_unused]] class MRenderer& Renderer) {}

    /** The type of drag that Drop takes, as LUILibrary::BeginDragSource names it; empty for none */
    [[nodiscard]] virtual FStringView GetDropType() const { return {}; }

    /** What Payload becomes when it is dropped on Level of Graph, as text that graph.paste takes, or why it cannot lie there */
    [[nodiscard]] virtual TResult<FString> Drop([[maybe_unused]] const MGraph& Graph, [[maybe_unused]] FStringView Payload, [[maybe_unused]] FStringView Level)
    {
        return MakeError("This cannot be dropped here.");
    }

protected:
    /** A pane that did not read a graph yet */
    MGraphPane() = default;
};

#pragma once

#include "Commands/CommandsTypes.h"
#include "CoreMinimal.h"
#include "Graphs/Data/FGraphPicture.h"
#include "Panels/MEditorTool.h"

// Tells which kinds of graphs the editor can make, and what is in one: it registers graph.kinds and graph.show
class MGraphViewsTool final : public MEditorTool
{
public: // Functions
    /** The tool's id */
    static constexpr FName ToolId = FName("Editor.GraphViews");

    /** The tool of InEditor */
    explicit MGraphViewsTool(class MEditorContext& InEditor);

private: // Functions
    /** The kinds of graphs, as a list */
    [[nodiscard]] FCommandResult ListKinds() const;

    /** The boxes of the graph that Arguments name, as a list */
    [[nodiscard]] TResult<FCommandResult> Show(const class MCommandArguments& Arguments) const;

    /** The names of the boxes that each box of Picture links to, the first few of them */
    [[nodiscard]] static TArray<FString> DescribeLinks(const FGraphPicture& Picture);

private: // Variables
    /** The editor */
    class MEditorContext& Editor;
};

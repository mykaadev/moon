#pragma once

#include "Authoring/Commands/Types/AuthoringCommandsTypes.h"
#include "Authoring/Graphs/Objects/MGraph.h"
#include "Core/Reflection/Objects/MStructObject.h"

// Reads and changes the graphs in asset files
class LGraphFilesLibrary final
{
public: // Functions
    LGraphFilesLibrary() = delete;

    /** The kind of the graph that the asset Entry holds; fails when it holds none */
    [[nodiscard]] static TResult<const FGraphKindDesc*> FindKind(const FAuthoringCommandContext& Context, const FAssetEntry& Entry);

    /** The object that the file of Entry holds now, to read with an MGraph of its kind */
    [[nodiscard]] static TResult<MStructObject> Read(const FAuthoringCommandContext& Context, const FAssetEntry& Entry);

    /** Everything that is wrong with Graph, also what only the tool of Context can tell */
    [[nodiscard]] static TArray<FGraphProblem> FindProblems(const FAuthoringCommandContext& Context, const MGraph& Graph);

    /** Runs Edit on the graph that the file of Entry holds now, and saves it as the change Title, which undo takes back. Nothing
     * changes when Edit fails */
    [[nodiscard]] static TResult<void> Change(class MTransactions& Transactions, const FAuthoringCommandContext& Context, FStringView Title,
        const FAssetEntry& Entry, const TFunction<TResult<void>(const MGraph& Graph)>& Edit);
};

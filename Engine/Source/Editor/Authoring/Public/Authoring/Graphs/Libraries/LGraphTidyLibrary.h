#pragma once

#include "Authoring/Graphs/Objects/MGraph.h"
#include "Authoring/Graphs/Types/FGraphPicture.h"
#include "Core/CoreMinimal.h"

// Places the nodes and groups of a graph so that it is easy to read
class LGraphTidyLibrary final
{
public: // Functions
    LGraphTidyLibrary() = delete;

    /** Places the nodes and groups that lie in Level, a group or a node, or the top when empty, in columns. Each one is to the right of
     * those that link to it. A comment stays around what lies in it, and the links lose their bends */
    static void Place(const MGraph& Graph, FStringView Level);

private: // Functions
    /** The new middle of each box of Picture */
    [[nodiscard]] static TArray<FVector2> FindPlaces(const FGraphPicture& Picture);

    /** The column of each slot, one to the right of the last of the slots Before it. One that closes a loop does not count */
    [[nodiscard]] static TArray<int32> FindColumns(const TArray<TArray<int32>>& Before);

    /** Fits Comment, one of Graph, around the boxes of Picture that lie in it and move to Places, with the room that it had around them */
    static void FitComment(FGraphComment& Comment, const FGraphPicture& Picture, const TArray<FVector2>& Places);
};

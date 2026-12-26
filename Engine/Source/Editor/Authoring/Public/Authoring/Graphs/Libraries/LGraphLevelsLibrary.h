#pragma once

#include "Authoring/Graphs/Objects/MGraph.h"
#include "Authoring/Graphs/Types/FGraphPicture.h"
#include "Core/CoreMinimal.h"

// Makes the picture of one level of a graph: its top, or the inside of a group or a node
class LGraphLevelsLibrary final
{
public: // Functions
    LGraphLevelsLibrary() = delete;

    /** The picture of what lies in Level, the id of a group or a node, or empty for the top. A group shows the pins of the links
     * that cross its border */
    [[nodiscard]] static FGraphPicture MakePicture(const MGraph& Graph, FStringView Level) { return MakePicture(Graph, Level, Graph.FindProblems()); }

    /** The same with Found, the problems of the whole graph */
    [[nodiscard]] static FGraphPicture MakePicture(const MGraph& Graph, FStringView Level, const TArray<FGraphProblem>& Found) { return MakePicture(Graph, Level, Found, {}); }

    /** The same, with all pins and fields of the nodes Open, by their ids */
    [[nodiscard]] static FGraphPicture MakePicture(const MGraph& Graph, FStringView Level, const TArray<FGraphProblem>& Found, TArrayView<const FString> Open);

    /** The id of the group or node that the part Id lies in; empty for the top. A link lies where it starts */
    [[nodiscard]] static FString GetLevel(const MGraph& Graph, FStringView Id);

    /** The ids of the levels from below the top to Level, the last one */
    [[nodiscard]] static TArray<FString> GetPath(const MGraph& Graph, FStringView Level);

    /** The name of the group or node Id */
    [[nodiscard]] static FString GetName(const MGraph& Graph, FStringView Id);

    /** The color of pins of the type Type, the same for each type in every graph */
    [[nodiscard]] static EUIHue GetTypeHue(FName Type);

private: // Functions
    /** The part Id or the one on Level that it lies in; empty when it lies elsewhere */
    [[nodiscard]] static FString FindBox(const TMap<FString, FString>& Holders, FStringView Id, FStringView Level);

    /** The group or node that each part lies in, by the id of the part */
    [[nodiscard]] static TMap<FString, FString> GetHolders(const MGraph& Graph);

    /** The ends of all links, as GetEnd writes them */
    [[nodiscard]] static TMap<FString, bool> GetEnds(const MGraph& Graph);

    /** One end of a link: the pin Pin of the node Node, on the side bInput */
    [[nodiscard]] static FString GetEnd(FStringView Node, FStringView Pin, bool bInput) { return FString::Format("{}{}{}", Node, bInput ? "<" : ">", Pin); }

    /** What a box says about Message, a problem of a node with the title Title, which stands above it already */
    [[nodiscard]] static FString GetShortProblem(FStringView Message, FStringView Title);

    /** Adds the pin Index of Desc to View, the box of Desc. It belongs to the node Id */
    static void AddPin(FGraphNodeView& View, const FGraphNodeDesc& Desc, int32 Index, FStringView Id);

    /** Gives View, the box of Desc, its size and its pins their places, with its corner at Corner */
    static void Place(FGraphNodeView& View, const FGraphNodeDesc& Desc, FVector2 Corner);

    /** The index of the pin Name of the node Id in the box View, or IndexNone */
    [[nodiscard]] static int32 FindPin(const FGraphNodeView& View, FStringView Id, FStringView Name, bool bInput);
};

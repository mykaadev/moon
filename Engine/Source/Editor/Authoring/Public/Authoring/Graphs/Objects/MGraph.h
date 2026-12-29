#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/FKindChoice.h"
#include "World/Graphs/Types/FGraphKindDesc.h"

// The values of one part of a graph that a person can change
struct FGraphPart final
{
    /** The type of the object */
    const FStructInfo* Struct = nullptr;

    /** What the node holds, or the link, the comment or the group itself */
    void* Object = nullptr;
};

// One graph that tools read and change, whatever its kind. It keeps the graph whole: no change leaves a link without its nodes
class MGraph final
{
public: // Functions
    /** The graph InGraph, an object of InKind's struct, which outlives this */
    MGraph(const FGraphKindDesc& InKind, void* InGraph)
        : Kind(InKind)
        , Graph(InGraph)
    {
    }

    /** The kind of the graph */
    [[nodiscard]] const FGraphKindDesc& GetKind() const { return Kind; }

    /** The object that holds the graph, of the kind's struct */
    [[nodiscard]] void* GetObject() const { return Graph; }

    /** The number of nodes */
    [[nodiscard]] int32 GetNodeCount() const { return GetCount(*Kind.Nodes); }

    /** The node at Index */
    [[nodiscard]] FGraphNode& GetNode(int32 Index) const { return Kind.GetNode(GetElement(*Kind.Nodes, Index)); }

    /** What the node at Index holds */
    [[nodiscard]] FAnyValue& GetValue(int32 Index) const { return Kind.GetValue(GetElement(*Kind.Nodes, Index)); }

    /** What the node at Index shows, and its pins */
    [[nodiscard]] FGraphNodeDesc Describe(int32 Index) const;

    /** The index of the node with the id Id, or IndexNone */
    [[nodiscard]] int32 FindNode(FStringView Id) const;

    /** The number of links */
    [[nodiscard]] int32 GetLinkCount() const { return GetCount(*Kind.Links); }

    /** The link at Index */
    [[nodiscard]] FGraphLink& GetLink(int32 Index) const { return Kind.GetLink(GetElement(*Kind.Links, Index)); }

    /** What the link at Index shows as an arrow */
    [[nodiscard]] FGraphLinkDesc DescribeLink(int32 Index) const;

    /** The index of the link with the id Id, or IndexNone */
    [[nodiscard]] int32 FindLink(FStringView Id) const;

    /** The comments, or null for a kind without */
    [[nodiscard]] TArray<FGraphComment>* GetComments() const { return Kind.GetComments != nullptr ? &Kind.GetComments(Graph) : nullptr; }

    /** The groups, or null for a kind without */
    [[nodiscard]] TArray<FGraphGroup>* GetGroups() const { return Kind.GetGroups != nullptr ? &Kind.GetGroups(Graph) : nullptr; }

    /** The values of the part Id; fails when there is none, or when no module has the type of the node */
    [[nodiscard]] TResult<FGraphPart> FindPart(FStringView Id) const;

    /** What a new node of the type Type shows, and its pins */
    [[nodiscard]] TResult<FGraphNodeDesc> DescribeType(FStringView Type) const;

    /** Adds a node that holds a Type, one of the names of the kind's values, at Place in the group or node Inside, with the nodes that lie in it from the start. Its id */
    [[nodiscard]] TResult<FString> AddNode(FStringView Type, FVector2 Place, FStringView Inside = "") const;

    /** Gives the part Id the id NewId, which no other part has */
    [[nodiscard]] TResult<void> SetId(FStringView Id, FStringView NewId) const;

    /** Why no link can go from the pin Out of the node From to the pin In of the node To */
    [[nodiscard]] TResult<void> CheckLink(FStringView From, FStringView Out, FStringView To, FStringView In) const;

    /** Links the pin Out of the node From to the pin In of the node To. A pin that takes one link loses its old one. The id of the link */
    [[nodiscard]] TResult<FString> AddLink(FStringView From, FStringView Out, FStringView To, FStringView In) const;

    /** Links From to To at the first pins that can be joined, those without a link first: Out and In when they have a name, else any. The id of the link */
    [[nodiscard]] TResult<FString> AddLinkAnywhere(FStringView From, FStringView Out, FStringView To, FStringView In) const;

    /** Adds a comment with the corner Place and the size Size. Its id */
    [[nodiscard]] TResult<FString> AddComment(FStringView Text, FVector2 Place, FVector2 Size, FStringView Inside = "") const;

    /** Puts the nodes, comments and groups Ids, which lie in one place, into a new group there. Its id */
    [[nodiscard]] TResult<FString> AddGroup(FStringView Text, const TArray<FString>& Ids) const;

    /** Takes the group Id away and leaves what lies in it in its place */
    [[nodiscard]] TResult<void> Ungroup(FStringView Id) const;

    /** Removes the parts Ids, what lies in them, and the links of the nodes that go */
    [[nodiscard]] TResult<void> Remove(const TArray<FString>& Ids) const;

    /** Moves the nodes, comments and groups Ids by Way */
    [[nodiscard]] TResult<void> Move(const TArray<FString>& Ids, FVector2 Way) const;

    /** The parts Ids, with what lies in them and the links between them, as text that Paste reads */
    [[nodiscard]] FString Copy(const TArray<FString>& Ids) const;

    /** Adds what Copy wrote of a graph of the same kind, with new ids and its top left corner at Place. The ids of the parts that lie in Inside */
    [[nodiscard]] TResult<TArray<FString>> Paste(FStringView Text, FVector2 Place, FStringView Inside = "") const;

    /** Everything that is wrong with it */
    [[nodiscard]] TArray<FGraphProblem> FindProblems() const;

private: // Functions
    /** The property of Struct with the value of the input Name while no link ends at it, or null */
    [[nodiscard]] static const FPropertyInfo* FindInputProperty(const FStructInfo& Struct, FStringView Name);

    /** What passes through an input with the value of Property */
    [[nodiscard]] static FName GetPinType(const FPropertyInfo& Property);

    /** The type of the kind's values with the name Type */
    [[nodiscard]] TResult<FKindChoice> FindType(FStringView Type) const;

    /** Why the node at Index, whose type is known, cannot lie in Inside */
    [[nodiscard]] TResult<void> CheckHolder(int32 Index, FStringView Inside) const;

    /** The number of elements of List, a list of the graph */
    [[nodiscard]] int32 GetCount(const FPropertyInfo& List) const { return List.List->GetNum(List.GetAddress(Graph)); }

    /** The element of List at Index */
    [[nodiscard]] void* GetElement(const FPropertyInfo& List, int32 Index) const { return List.List->GetElement(List.GetAddress(Graph), Index); }

    /** Adds an element to List and gives it */
    void* AddElement(const FPropertyInfo& List) const;

    /** Removes the elements of List for which ShouldRemove, asked with the index, is true */
    void RemoveElements(const FPropertyInfo& List, const TFunction<bool(int32 Index)>& ShouldRemove) const;

    /** Runs Visit on the id, the place and the id of the holder of each node, comment and group */
    void VisitParts(const TFunction<void(FString& Id, FVector2& Place, FString& Inside)>& Visit) const;

    /** True when a part of the graph has the id Id */
    [[nodiscard]] bool HasPart(FStringView Id) const;

    /** An id that no part of the graph has */
    [[nodiscard]] FString MakeId() const;

    /** Ids and the ids of everything that lies in them */
    [[nodiscard]] TArray<FString> AddInner(const TArray<FString>& Ids) const;

    /** Fails with the first of Ids that no part has, or when there is none */
    [[nodiscard]] TResult<void> CheckParts(const TArray<FString>& Ids) const;

private: // Variables
    /** The kind of the graph */
    const FGraphKindDesc& Kind;

    /** The object */
    void* Graph;
};

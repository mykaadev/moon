#pragma once

#include "Core/Reflection/Libraries/LReflectionLibrary.h"
#include "Core/Reflection/Types/FAnyValue.h"
#include "World/Graphs/Types/GraphKindTypes.h"

// A kind of graphs: how tools reach the parts of a graph whose type they do not know. LGraphKindsLibrary::Register makes it
struct FGraphKindDesc final
{
    /** The type of its assets, such as "SkillTree" */
    FName Name;

    /** The struct that an asset holds */
    const FStructInfo* Struct = nullptr;

    /** The property that holds the nodes, a list of a struct that derives from FGraphNode */
    const FPropertyInfo* Nodes = nullptr;

    /** The property that holds the links, a list of FGraphLink or a struct that derives from it */
    const FPropertyInfo* Links = nullptr;

    /** The kind of the values that a node can hold */
    const FKindInfo* Values = nullptr;

    /** An element of the list of nodes as a node */
    FGraphNode& (*GetNode)(void* Element) = nullptr;

    /** What an element of the list of nodes holds */
    FAnyValue& (*GetValue)(void* Element) = nullptr;

    /** What an element of the list of nodes holds, when a module has its type now; else null */
    const FGraphValue* (*FindValue)(const void* Element) = nullptr;

    /** An element of the list of links as a link */
    FGraphLink& (*GetLink)(void* Element) = nullptr;

    /** The comments of Graph. Null for a kind that has none */
    TArray<FGraphComment>& (*GetComments)(void* Graph) = nullptr;

    /** The groups of Graph. Null for a kind that has none */
    TArray<FGraphGroup>& (*GetGroups)(void* Graph) = nullptr;

    /** True when what passes through a pin of the type Out fits one of the type In. Null when only the same type does */
    bool (*CanJoin)(FName Out, FName In) = nullptr;

    /** Why no link can go from From to To, two elements of the list of nodes. Null when only the pins decide */
    TResult<void> (*CanLink)(const void* From, const void* To) = nullptr;

    /** Why Node, an element of the list of nodes, cannot lie in Holder, which is null for the top of the graph. Null when every node can lie anywhere */
    TResult<void> (*CanAdd)(const void* Node, const void* Holder) = nullptr;

    /** Says what Link, an element of the list of links, shows as an arrow. Null when it shows nothing */
    void (*DescribeLink)(const void* Link, FGraphLinkDesc& Out) = nullptr;

    /** Adds the names of the values of Graph that its nodes and rules can look at to Out. Null for a kind without values */
    void (*AddValueNames)(const void* Graph, TArray<FString>& Out) = nullptr;

    /** Adds what is wrong with Graph to Out. Null when only the parts can be wrong */
    void (*Check)(const void* Graph, TArray<FGraphProblem>& Out) = nullptr;
};

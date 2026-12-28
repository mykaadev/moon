#pragma once

#include "Assets/Registries/MAssetTypeRegistry.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "World/DataFiles/Libraries/LDataAssetTypesLibrary.h"
#include "World/Graphs/Registries/MGraphKindRegistry.h"

// Makes a struct a type of asset that is edited as a graph
class LGraphKindsLibrary final
{
public: // Functions
    LGraphKindsLibrary() = delete;

    /**
     * Registers GraphType, a struct with these lists:
     * Nodes, of a struct that derives from FGraphNode and has a TAnyOf called Value, whose types derive from FGraphValue;
     * Links, of FGraphLink or a struct that derives from it;
     * and, when its graphs have them, Comments of FGraphComment and Groups of FGraphGroup.
     *
     * GraphType can have the functions
     * TResult<void> CanLink(From, To), static, with the base struct of the values, which says why a link cannot be made;
     * TResult<void> CanAdd(Node, Holder), static, which says why a node cannot lie in the node Holder, null for the top of the graph;
     * void AddValueNames(TArray<FString>& Out) const, which gives the names of its values, for the fields with Options("GraphValues");
     * void Check(TArray<FGraphProblem>& Out) const, which finds what is wrong with a whole graph.
     *
     * Look has the icon and the color of the asset type
     */
    template <typename GraphType>
    static void Register(MRegistries& Registries, FAssetTypeDesc Look = FAssetTypeDesc())
    {
        using NodeType = typename TListOf<decltype(GraphType::Nodes)>::ElementType;
        using LinkType = typename TListOf<decltype(GraphType::Links)>::ElementType;
        static_assert(TIsDerivedFrom<NodeType, FGraphNode>, "The elements of Nodes derive from FGraphNode.");
        static_assert(TIsDerivedFrom<LinkType, FGraphLink>, "The elements of Links are FGraphLink, or derive from it.");
        FGraphKindDesc Desc;
        Desc.Struct = &LReflectionLibrary::GetStruct<GraphType>();
        Desc.Nodes = LReflectionLibrary::FindProperty(*Desc.Struct, "Nodes");
        Desc.Links = LReflectionLibrary::FindProperty(*Desc.Struct, "Links");
        const FPropertyInfo* const Value = LReflectionLibrary::FindProperty(LReflectionLibrary::GetStruct<NodeType>(), "Value");
        ENGINE_CHECKF(Desc.Nodes != nullptr && Desc.Links != nullptr && Value != nullptr,
            "{} is a graph, so mark its Nodes, its Links and the Value of its nodes with MPROPERTY.", Desc.Struct->Name);
        Desc.Values = Value->Kind;
        Desc.GetNode = [](void* Element) -> FGraphNode& { return *static_cast<NodeType*>(Element); };
        Desc.GetValue = [](void* Element) -> FAnyValue& { return static_cast<NodeType*>(Element)->Value; };
        Desc.FindValue = [](const void* Element) -> const FGraphValue* { return static_cast<const NodeType*>(Element)->Value.Get(); };
        Desc.GetLink = [](void* Element) -> FGraphLink& { return *static_cast<LinkType*>(Element); };
        if constexpr (requires(GraphType& Graph) { Graph.Comments; })
        {
            Desc.GetComments = [](void* Graph) -> TArray<FGraphComment>& { return static_cast<GraphType*>(Graph)->Comments; };
        }
        if constexpr (requires(GraphType& Graph) { Graph.Groups; })
        {
            Desc.GetGroups = [](void* Graph) -> TArray<FGraphGroup>& { return static_cast<GraphType*>(Graph)->Groups; };
        }
        if constexpr (requires(FName Type) { GraphType::CanJoin(Type, Type); })
        {
            Desc.CanJoin = [](FName Out, FName In) { return GraphType::CanJoin(Out, In); };
        }
        if constexpr (requires(const NodeType& Node) { GraphType::CanLink(*Node.Value.Get(), *Node.Value.Get()); })
        {
            Desc.CanLink = [](const void* From, const void* To) -> TResult<void>
            {
                return GraphType::CanLink(*static_cast<const NodeType*>(From)->Value.Get(), *static_cast<const NodeType*>(To)->Value.Get());
            };
        }
        if constexpr (requires(const NodeType& Node) { GraphType::CanAdd(*Node.Value.Get(), Node.Value.Get()); })
        {
            Desc.CanAdd = [](const void* Node, const void* Holder) -> TResult<void>
            {
                return GraphType::CanAdd(*static_cast<const NodeType*>(Node)->Value.Get(), Holder != nullptr ? static_cast<const NodeType*>(Holder)->Value.Get() : nullptr);
            };
        }
        if constexpr (requires(const LinkType& Link, FGraphLinkDesc& Out) { Link.Describe(Out); })
        {
            Desc.DescribeLink = [](const void* Link, FGraphLinkDesc& Out) { static_cast<const LinkType*>(Link)->Describe(Out); };
        }
        if constexpr (requires(const GraphType& Graph, TArray<FString>& Out) { Graph.AddValueNames(Out); })
        {
            Desc.AddValueNames = [](const void* Graph, TArray<FString>& Out) { static_cast<const GraphType*>(Graph)->AddValueNames(Out); };
        }
        if constexpr (requires(const GraphType& Graph, TArray<FGraphProblem>& Out) { Graph.Check(Out); })
        {
            Desc.Check = [](const void* Graph, TArray<FGraphProblem>& Out) { static_cast<const GraphType*>(Graph)->Check(Out); };
        }
        Desc.Name = LDataAssetTypesLibrary::Register<GraphType>(Registries.GetRegistry<MAssetTypeRegistry>(), MoveTemp(Look));
        Registries.GetRegistry<MGraphKindRegistry>().Register(MoveTemp(Desc));
    }
};

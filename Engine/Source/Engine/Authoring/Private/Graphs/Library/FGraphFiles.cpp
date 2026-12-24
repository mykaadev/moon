#include "Graphs/Library/FGraphFiles.h"

#include "Assets/Library/FAssetValues.h"
#include "Assets/MAssetRegistry.h"
#include "Assets/MAssetTypes.h"
#include "Graphs/MGraphKinds.h"

TResult<const FGraphKindDesc*> FGraphFiles::FindKind(const FAuthoringCommandContext& Context, const FAssetEntry& Entry)
{
    const FGraphKindDesc* const Kind = Context.GraphKinds != nullptr ? Context.GraphKinds->FindDesc(Entry.Type) : nullptr;
    if (Kind == nullptr)
    {
        const FAssetTypeDesc* const Type = Context.Assets->GetAssetTypes().FindDesc(Entry.Type);
        return MakeError("'{}' is a {}, not a graph. graph.kinds lists the kinds of graphs.", MAssetRegistry::GetDisplayName(Entry),
            Type != nullptr ? Type->GetNoun() : FString(Entry.Type.GetText()));
    }
    return Kind;
}

TResult<MStructObject> FGraphFiles::Read(const FAuthoringCommandContext& Context, const FAssetEntry& Entry)
{
    ENGINE_RETURN_IF_ERROR(FindKind(Context, Entry));
    return FAssetValues::Read(*Context.Assets, *Context.Types, Entry.Id);
}

TArray<FGraphProblem> FGraphFiles::FindProblems(const FAuthoringCommandContext& Context, const MGraph& Graph)
{
    TArray<FGraphProblem> Problems = Graph.FindProblems();
    if (Context.CheckGraph)
    {
        Context.CheckGraph(Graph, Problems);
    }
    return Problems;
}

TResult<void> FGraphFiles::Change(MTransactions& Transactions, const FAuthoringCommandContext& Context, FStringView Title,
    const FAssetEntry& Entry, const TFunction<TResult<void>(const MGraph& Graph)>& Edit)
{
    const TResult<const FGraphKindDesc*> Kind = FindKind(Context, Entry);
    ENGINE_RETURN_IF_ERROR(Kind);
    return FAssetValues::Change(Transactions, *Context.Assets, *Context.Types, Title, Entry.Id, [&Kind, &Edit](const MStructObject& Values)
    {
        return Edit(MGraph(**Kind, Values.Get()));
    });
}

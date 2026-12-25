#include "AnimationGraphEditor/MAnimationGraphPane.h"

#include "AnimationGraphEditor/Library/FAnimationGraphPane.h"
#include "AnimationGraphEditor/UI/SAnimationGraphPane.h"
#include "AnimationGraphs/Data/FAnimationGraph.h"
#include "Graphs/MGraph.h"

MAnimationGraphPane::MAnimationGraphPane(MEditorContext& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
}

void MAnimationGraphPane::Read(const MGraph& Graph)
{
    FAnimationGraphPane::Read(Data, *static_cast<const FAnimationGraph*>(Graph.GetObject()));
}

void MAnimationGraphPane::Choose(const TArray<FString>& Ids)
{
    Data.Chosen = Ids;
}

void MAnimationGraphPane::Update(FGraphPicture& Picture, FStringView)
{
    FAnimationGraphPane::Update(Data, Editor);
    FAnimationGraphPane::Light(Data, Picture);
}

void MAnimationGraphPane::Draw(FVector2 Size)
{
    SAnimationGraphPane(Data, Editor).Draw(Size);
}

void MAnimationGraphPane::Render(MRenderer& Renderer)
{
    if (Data.Scene.IsValid())
    {
        Data.Scene->Render(Renderer);
    }
}

TResult<FString> MAnimationGraphPane::Drop(const MGraph& Graph, FStringView Payload, FStringView Level)
{
    return FAnimationGraphPane::MakeParts(Graph, Payload, Level);
}

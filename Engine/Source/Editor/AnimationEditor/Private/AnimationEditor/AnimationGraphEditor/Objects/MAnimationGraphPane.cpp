#include "AnimationEditor/AnimationGraphEditor/Objects/MAnimationGraphPane.h"

#include "Animation/AnimationGraphs/Types/FAnimationGraph.h"
#include "AnimationEditor/AnimationGraphEditor/Libraries/LAnimationGraphPaneLibrary.h"
#include "AnimationEditor/AnimationGraphEditor/Widgets/WAnimationGraphPaneWidget.h"
#include "Authoring/Graphs/Objects/MGraph.h"

MAnimationGraphPane::MAnimationGraphPane(IEditorContext& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
}

void MAnimationGraphPane::Read(const MGraph& Graph)
{
    LAnimationGraphPaneLibrary::Read(Data, *static_cast<const FAnimationGraph*>(Graph.GetObject()));
}

void MAnimationGraphPane::Choose(const TArray<FString>& Ids)
{
    Data.Chosen = Ids;
}

void MAnimationGraphPane::Update(FGraphPicture& Picture, FStringView)
{
    LAnimationGraphPaneLibrary::Update(Data, Editor);
    LAnimationGraphPaneLibrary::Light(Data, Picture);
}

void MAnimationGraphPane::Draw(FVector2 Size)
{
    WAnimationGraphPaneWidget(Data, Editor).Draw(Size);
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
    return LAnimationGraphPaneLibrary::MakeParts(Graph, Payload, Level);
}

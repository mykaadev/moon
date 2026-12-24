#include "BlueprintEditor/MBlueprintPane.h"

#include "BlueprintEditor/Library/FBlueprintPane.h"
#include "BlueprintEditor/UI/SBlueprintPane.h"
#include "Blueprints/Data/FAnimationBlueprint.h"
#include "Graphs/MGraph.h"

MBlueprintPane::MBlueprintPane(MEditorContext& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
}

void MBlueprintPane::Read(const MGraph& Graph)
{
    FBlueprintPane::Read(Data, *static_cast<const FAnimationBlueprint*>(Graph.GetObject()));
}

void MBlueprintPane::Update(FGraphPicture& Picture, FStringView)
{
    FBlueprintPane::Update(Data, Editor);
    FBlueprintPane::Light(Data, Picture);
}

void MBlueprintPane::Draw(FVector2 Size)
{
    SBlueprintPane(Data, Editor).Draw(Size);
}

TResult<FString> MBlueprintPane::Drop(const MGraph& Graph, FStringView Payload, FStringView Level)
{
    return FBlueprintPane::MakeParts(Graph, Payload, Level);
}

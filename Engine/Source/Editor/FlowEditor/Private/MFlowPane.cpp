#include "MFlowPane.h"

#include "Library/FFlowPane.h"
#include "UI/SFlowPane.h"

MFlowPane::MFlowPane(MEditorContext& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
}

void MFlowPane::Update(FGraphPicture& Picture, FStringView)
{
    FFlowPane::Update(Data, Editor);
    FFlowPane::Light(Data, Editor, Picture);
}

void MFlowPane::Draw(FVector2 Size)
{
    SFlowPane(Data, Editor).Draw(Size);
}

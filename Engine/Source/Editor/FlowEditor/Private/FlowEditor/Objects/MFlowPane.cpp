#include "FlowEditor/Objects/MFlowPane.h"

#include "FlowEditor/Libraries/LFlowPaneLibrary.h"
#include "FlowEditor/Widgets/WFlowPaneWidget.h"

MFlowPane::MFlowPane(IEditorContext& InEditor, FAssetId Asset)
    : Editor(InEditor)
{
    Data.Asset = Asset;
}

void MFlowPane::Update(FGraphPicture& Picture, FStringView)
{
    LFlowPaneLibrary::Update(Data, Editor);
    LFlowPaneLibrary::Light(Data, Editor, Picture);
}

void MFlowPane::Draw(FVector2 Size)
{
    WFlowPaneWidget(Data, Editor).Draw(Size);
}

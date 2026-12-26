#pragma once

#include "Core/CoreMinimal.h"
#include "EditorFramework/Graphs/Objects/MGraphPane.h"
#include "FlowEditor/Types/FFlowPaneData.h"

// The panel beside a flow: its runs in the game that plays, what each step waits for, and buttons to answer and skip
class MFlowPane final : public MGraphPane
{
public: // Functions
    /** The panel of the flow Asset in InEditor */
    MFlowPane(class IEditorContext& InEditor, FAssetId Asset);

    void Update(FGraphPicture& Picture, FStringView Level) override;

    void Draw(FVector2 Size) override;

private: // Variables
    /** The editor */
    IEditorContext& Editor;

    /** The state, which the library writes */
    FFlowPaneData Data;
};

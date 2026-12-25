#pragma once

#include "CoreMinimal.h"
#include "Data/FFlowPaneData.h"
#include "Graphs/MGraphPane.h"

// The panel beside a flow: its runs in the game that plays, what each step waits for, and buttons to answer and skip
class MFlowPane final : public MGraphPane
{
public: // Functions
    /** The panel of the flow Asset in InEditor */
    MFlowPane(class MEditorContext& InEditor, FAssetId Asset);

    void Update(FGraphPicture& Picture, FStringView Level) override;

    void Draw(FVector2 Size) override;

private: // Variables
    /** The editor */
    MEditorContext& Editor;

    /** The state, which the library writes */
    FFlowPaneData Data;
};

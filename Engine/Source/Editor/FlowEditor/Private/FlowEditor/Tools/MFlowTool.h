#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "EditorFramework/Panels/Tools/MEditorTool.h"

// The commands about the flows of the game that plays, and Play From Here
class MFlowTool final : public MEditorTool
{
public: // Functions
    /** The tool of InEditor */
    explicit MFlowTool(class IEditorContext& InEditor);

    //~ Begin MEditorTool
    void Update() override;
    //~ End MEditorTool

    /** Its id */
    static constexpr FName ToolId = "Flows";

private: // Functions
    /** Plays the game when it does not yet, and takes the flow Asset to the step Node once it runs */
    TResult<FCommandResult> PlayFrom(FAssetId Asset, FStringView Node);

private: // Variables
    /** The editor */
    IEditorContext& Editor;

    /** The flow and the step that wait until the flow runs; not valid for none */
    FAssetId Pending;
    FString PendingNode;

    /** The frames in which it may still start by itself */
    int32 FramesLeft = 0;
};

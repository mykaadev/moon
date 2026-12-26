#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "EditorFramework/EditorContext/Interfaces/IEditorContext.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MGraphPaneRegistry.h"
#include "FlowEditor/Objects/MFlowPane.h"
#include "FlowEditor/Tools/MFlowTool.h"

// The panel beside flows, also beside those of a type that a project makes, and the commands about them
class MFlowEditorModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        FGraphPaneDesc Pane;
        Pane.Id = "Flow.Now";
        Pane.Kind = "Flow";
        Pane.Title = "Now";
        Pane.Create = [](IEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MGraphPane>
        {
            return MakeUnique<MFlowPane>(Editor, Asset);
        };
        Registries.GetRegistry<MGraphPaneRegistry>().Register(MoveTemp(Pane));

        FEditorToolDesc Tool;
        Tool.Id = MFlowTool::ToolId;
        Tool.Create = [](IEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<MFlowTool>(Editor);
        };
        Registries.GetRegistry<MEditorToolRegistry>().Register(MoveTemp(Tool));
    }
};

IMPLEMENT_MODULE(MFlowEditorModule)

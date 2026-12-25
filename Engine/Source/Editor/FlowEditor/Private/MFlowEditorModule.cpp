#include "EditorContext/MEditorContext.h"
#include "EditorRegistries/MEditorTools.h"
#include "EditorRegistries/MGraphPanes.h"
#include "MFlowPane.h"
#include "MFlowTool.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"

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
        Pane.Create = [](MEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MGraphPane>
        {
            return MakeUnique<MFlowPane>(Editor, Asset);
        };
        Registries.GetRegistry<MGraphPanes>().Register(MoveTemp(Pane));

        FEditorToolDesc Tool;
        Tool.Id = MFlowTool::ToolId;
        Tool.Create = [](MEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<MFlowTool>(Editor);
        };
        Registries.GetRegistry<MEditorTools>().Register(MoveTemp(Tool));
    }
};

IMPLEMENT_MODULE(MFlowEditorModule)

#include "AssetViewerPanel/UI/SAssetViewerPanel.h"
#include "ContentBrowserPanel/UI/SContentBrowserPanel.h"
#include "DetailsPanel/UI/SDetailsPanel.h"
#include "EditorRegistries/MEditorTools.h"
#include "HistoryPanel/UI/SHistoryPanel.h"
#include "MEditor.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "OutlinerPanel/UI/SOutlinerPanel.h"
#include "PrefabInstancesPanel/UI/SPrefabInstancesPanel.h"
#include "ProblemsPanel/UI/SProblemsPanel.h"
#include "ProjectSettingsPanel/UI/SProjectSettingsPanel.h"
#include "ViewportPanel/UI/SViewportPanel.h"

// The editor shell's one module class: the hook through which the shell's own tools register their descs
class MEditorShellModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        // The editor makes the tools in this order, and the Window menu keeps it among equal MenuOrders
        MEditorTools& Tools = Registries.Get<MEditorTools>();
        RegisterTool<SViewportPanel>(Tools);
        RegisterTool<SOutlinerPanel>(Tools);
        RegisterTool<SDetailsPanel>(Tools);
        RegisterTool<SContentBrowserPanel>(Tools);
        RegisterTool<SAssetViewerPanel>(Tools);
        RegisterTool<SHistoryPanel>(Tools);
        RegisterTool<SProblemsPanel>(Tools);
        RegisterTool<SPrefabInstancesPanel>(Tools);
        RegisterTool<SProjectSettingsPanel>(Tools);
    }

private: // Functions
    /** Registers ToolType under its ToolId, made for the editor that starts */
    template <typename ToolType>
    static void RegisterTool(MEditorTools& Tools)
    {
        Tools.Register({
            .Id = ToolType::ToolId,
            .Create = [](MEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<ToolType>(static_cast<MEditor&>(Editor));
        },
        });
    }
};

IMPLEMENT_MODULE(MEditorShellModule)

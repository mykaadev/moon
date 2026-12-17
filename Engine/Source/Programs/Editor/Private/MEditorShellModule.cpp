#include "AssetViewerPanel/UI/SAssetViewerPanel.h"
#include "Builds/MBuildsTool.h"
#include "CommandPalette/UI/SCommandPalette.h"
#include "ContentBrowserPanel/UI/SContentBrowserPanel.h"
#include "DetailsPanel/UI/SDetailsPanel.h"
#include "EditorRegistries/MEditorTools.h"
#include "HistoryPanel/UI/SHistoryPanel.h"
#include "ImportDialog/MImportDialogTool.h"
#include "MEditor.h"
#include "MainWindow/MMainWindowTool.h"
#include "MainWindow/UI/SEditorStatusBar.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "OutlinerPanel/UI/SOutlinerPanel.h"
#include "PlayChanges/MPlayChangesTool.h"
#include "PrefabInstancesPanel/UI/SPrefabInstancesPanel.h"
#include "ProblemsPanel/MProblemsTool.h"
#include "ProjectSettingsPanel/UI/SProjectSettingsPanel.h"
#include "SceneDialogs/MSceneDialogsTool.h"
#include "Scripts/MScriptsTool.h"
#include "Tasks/MTasksTool.h"
#include "Thumbnails/MAssetThumbnailsTool.h"
#include "ViewportPanel/UI/SViewportPanel.h"

// The editor shell's one module class: the hook through which the shell's own tools register their descs
class MEditorShellModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        // The editor makes the tools in this order, updates and draws them in it each frame, and destroys them in
        // reverse; the bars and dialogs come first and draw in this order, the asset pictures next so they go after
        // every panel that shows them, the background tasks next so the builds' task leaves them before they go, and
        // the Window menu keeps the panels' order among equal MenuOrders
        MEditorTools& Tools = Registries.GetRegistry<MEditorTools>();
        RegisterTool<MMainWindowTool>(Tools);
        RegisterTool<SEditorStatusBar>(Tools);
        RegisterTool<SCommandPalette>(Tools);
        RegisterTool<MImportDialogTool>(Tools);
        RegisterTool<MSceneDialogsTool>(Tools);
        RegisterTool<MAssetThumbnailsTool>(Tools);
        RegisterTool<MTasksTool>(Tools);
        RegisterTool<MBuildsTool>(Tools);
        RegisterTool<SViewportPanel>(Tools);
        RegisterTool<SOutlinerPanel>(Tools);
        RegisterTool<SDetailsPanel>(Tools);
        RegisterTool<SContentBrowserPanel>(Tools);
        RegisterTool<SAssetViewerPanel>(Tools);
        RegisterTool<SHistoryPanel>(Tools);
        RegisterTool<MPlayChangesTool>(Tools);
        RegisterTool<MProblemsTool>(Tools);
        RegisterTool<SPrefabInstancesPanel>(Tools);
        RegisterTool<SProjectSettingsPanel>(Tools);

        // Command files run last each frame, once the tasks advanced
        RegisterTool<MScriptsTool>(Tools);
    }

private: // Functions
    /** Registers ToolType under its ToolId, made for the editor that starts; only MEditor makes tools, so the context is it */
    template <typename ToolType>
    static void RegisterTool(MEditorTools& Tools)
    {
        FEditorToolDesc Desc;
        Desc.Id = ToolType::ToolId;
        Desc.Create = [](MEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<ToolType>(static_cast<MEditor&>(Editor));
        };
        Tools.Register(MoveTemp(Desc));
    }
};

IMPLEMENT_MODULE(MEditorShellModule)

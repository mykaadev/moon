#include "AssetTabs/MAssetTabsTool.h"
#include "Assets/FAssetsAssetTypes.h"
#include "Audio/FAudioAssetTypes.h"
#include "AudioMixerPanel/UI/SAudioMixerPanel.h"
#include "Autosave/MAutosaveTool.h"
#include "Builds/MBuildsTool.h"
#include "Builds/UI/SShareGamePanel.h"
#include "CommandBar/MCommandBarTool.h"
#include "Common/Library/FEditorFields.h"
#include "ContentBrowserPanel/UI/SContentBrowserPanel.h"
#include "Cooking/MCookingTool.h"
#include "DataEditor/MDataAssetEditor.h"
#include "DebugDrawPanel/UI/SDebugDrawPanel.h"
#include "DetailsPanel/UI/SDetailsPanel.h"
#include "EditorRegistries/MAssetEditors.h"
#include "EditorRegistries/MAssetValues.h"
#include "EditorRegistries/MEditorTools.h"
#include "EditorRegistries/MGraphViews.h"
#include "EditorSettings/Data/FContentBrowserSettings.h"
#include "EditorSettings/Data/FEditorSettings.h"
#include "FlipbookEditor/MFlipbookAssetEditor.h"
#include "GameUI/FGameUIAssetTypes.h"
#include "GraphViews/MGraphViewsTool.h"
#include "HistoryPanel/UI/SHistoryPanel.h"
#include "ImportDialog/MImportDialogTool.h"
#include "Input/FInputAssetTypes.h"
#include "InputEditor/MInputAssetEditor.h"
#include "LightsPanel/UI/SLightsPanel.h"
#include "MEditor.h"
#include "MainWindow/MMainWindowTool.h"
#include "MainWindow/UI/SEditorStatusBar.h"
#include "Modules/MModule.h"
#include "Modules/MRegistries.h"
#include "OutlinerPanel/UI/SOutlinerPanel.h"
#include "PhysicsPanel/UI/SPhysicsPanel.h"
#include "PlayChanges/MPlayChangesTool.h"
#include "PrefabInstancesPanel/UI/SPrefabInstancesPanel.h"
#include "ProblemsPanel/MProblemsTool.h"
#include "ProjectSettingsPanel/UI/SProjectSettingsPanel.h"
#include "ReferencesPanel/Library/FReferences.h"
#include "ReferencesPanel/UI/SReferencesPanel.h"
#include "SceneDialogs/MSceneDialogsTool.h"
#include "Scripts/MScriptsTool.h"
#include "Settings/MSettings.h"
#include "SharedPropertiesPanel/Library/FAssetValueTypes.h"
#include "SharedPropertiesPanel/UI/SSharedPropertiesPanel.h"
#include "SoundEditor/MSoundAssetEditor.h"
#include "SpriteEditor/MSpriteAssetEditor.h"
#include "StyleEditor/MStyleAssetEditor.h"
#include "Tasks/MTasksTool.h"
#include "TestsPanel/UI/STestsPanel.h"
#include "Thumbnails/MAssetThumbnailsTool.h"
#include "ViewportPanel/UI/SViewportPanel.h"
#include "WidgetEditor/MWidgetAssetEditor.h"
#include "World/FWorldAssetTypes.h"

// The editor shell's one module class, where its own tools register their descs
class MEditorShellModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MSettings& Settings = Registries.GetRegistry<MSettings>();
        Settings.Register<FEditorSettings>();
        Settings.Register<FContentBrowserSettings>();

        // The editor makes, updates and draws tools in this order and destroys them in reverse
        MEditorTools& Tools = Registries.GetRegistry<MEditorTools>();
        RegisterTool<MMainWindowTool>(Tools);
        RegisterTool<SEditorStatusBar>(Tools);
        RegisterTool<MCommandBarTool>(Tools);
        RegisterTool<MImportDialogTool>(Tools);
        RegisterTool<MSceneDialogsTool>(Tools);
        RegisterTool<MAutosaveTool>(Tools);
        RegisterTool<MAssetThumbnailsTool>(Tools);
        RegisterTool<MTasksTool>(Tools);
        RegisterTool<MCookingTool>(Tools);
        RegisterTool<MBuildsTool>(Tools);
        RegisterTool<SShareGamePanel>(Tools);
        RegisterTool<SViewportPanel>(Tools);
        RegisterTool<SOutlinerPanel>(Tools);
        RegisterTool<SDetailsPanel>(Tools);
        RegisterTool<SContentBrowserPanel>(Tools);
        RegisterTool<MAssetTabsTool>(Tools);
        RegisterTool<SHistoryPanel>(Tools);
        RegisterTool<MPlayChangesTool>(Tools);
        RegisterTool<MProblemsTool>(Tools);
        RegisterTool<SPrefabInstancesPanel>(Tools);
        RegisterTool<SReferencesPanel>(Tools);
        RegisterTool<MGraphViewsTool>(Tools);
        RegisterTool<SSharedPropertiesPanel>(Tools);
        RegisterTool<SAudioMixerPanel>(Tools);
        RegisterTool<SLightsPanel>(Tools);
        RegisterTool<SPhysicsPanel>(Tools);
        RegisterTool<SDebugDrawPanel>(Tools);
        RegisterTool<STestsPanel>(Tools);
        RegisterTool<SProjectSettingsPanel>(Tools);

        // Command files run last each frame, once the tasks advanced
        RegisterTool<MScriptsTool>(Tools);

        FGraphViewDesc References;
        References.Kind = FReferences::GraphKind;
        References.Label = "References";
        References.Description = "What uses an asset, and what the asset uses. It is about an asset: its name, its path or its id";
        References.Make = &FReferences::MakeGraph;
        Registries.GetRegistry<MGraphViews>().Register(MoveTemp(References));

        FEditorFields::RegisterOptions(Registries);
        FAssetValueTypes::Register(Registries.GetRegistry<MAssetValues>());
        MAssetEditors& AssetEditors = Registries.GetRegistry<MAssetEditors>();
        RegisterAssetEditor<MInputAssetEditor>(AssetEditors, FInputAssetTypes::InputActions);
        RegisterAssetEditor<MDataAssetEditor>(AssetEditors, FAssetsAssetTypes::Data);
        RegisterAssetEditor<MWidgetAssetEditor>(AssetEditors, FGameUIAssetTypes::Widget);
        RegisterAssetEditor<MStyleAssetEditor>(AssetEditors, FGameUIAssetTypes::Style);
        RegisterAssetEditor<MSpriteAssetEditor>(AssetEditors, FAssetsAssetTypes::Texture);
        RegisterAssetEditor<MFlipbookAssetEditor>(AssetEditors, FWorldAssetTypes::Flipbook);
        RegisterAssetEditor<MSoundAssetEditor>(AssetEditors, FAudioAssetTypes::Sound);
    }

private: // Functions
    /** Registers ToolType under its ToolId, made for the editor that starts */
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

    /** Registers EditorType as what a tab shows for the assets of Type */
    template <typename EditorType>
    static void RegisterAssetEditor(MAssetEditors& AssetEditors, FName Type)
    {
        FAssetEditorDesc Desc;
        Desc.Type = Type;
        Desc.Create = [](MEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MAssetEditor>
        {
            return MakeUnique<EditorType>(static_cast<MEditor&>(Editor), Asset);
        };
        AssetEditors.Register(MoveTemp(Desc));
    }
};

IMPLEMENT_MODULE(MEditorShellModule)

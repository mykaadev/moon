#include "Assets/Types/FAssetsAssetTypes.h"
#include "Audio/Types/FAudioAssetTypes.h"
#include "Core/Modules/Objects/MModule.h"
#include "Core/Modules/Objects/MRegistries.h"
#include "Core/Settings/Registries/MSettingRegistry.h"
#include "Editor/AssetTabs/Tools/MAssetTabsTool.h"
#include "Editor/AssetViewerPanel/Objects/MMaterialPreviewPane.h"
#include "Editor/AudioMixerPanel/Tools/MAudioMixerTool.h"
#include "Editor/Autosave/Tools/MAutosaveTool.h"
#include "Editor/Builds/Tools/MBuildsTool.h"
#include "Editor/Builds/Tools/MShareGameTool.h"
#include "Editor/CommandBar/Tools/MCommandBarTool.h"
#include "Editor/Common/Libraries/LEditorFieldsLibrary.h"
#include "Editor/ContentBrowserPanel/Tools/MContentBrowserTool.h"
#include "Editor/Cooking/Tools/MCookingTool.h"
#include "Editor/DataEditor/Objects/MDataAssetEditor.h"
#include "Editor/DebugDrawPanel/Tools/MDebugDrawTool.h"
#include "Editor/DetailsPanel/Tools/MDetailsTool.h"
#include "Editor/FlipbookEditor/Objects/MFlipbookAssetEditor.h"
#include "Editor/GraphViews/Tools/MGraphViewsTool.h"
#include "Editor/HistoryPanel/Tools/MHistoryTool.h"
#include "Editor/ImportDialog/Tools/MImportDialogTool.h"
#include "Editor/InputEditor/Objects/MInputAssetEditor.h"
#include "Editor/LightsPanel/Tools/MLightsTool.h"
#include "Editor/MainWindow/Tools/MEditorStatusBarTool.h"
#include "Editor/MainWindow/Tools/MMainWindowTool.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/OutlinerPanel/Tools/MOutlinerTool.h"
#include "Editor/PhysicsPanel/Tools/MPhysicsTool.h"
#include "Editor/PlayChanges/Tools/MPlayChangesTool.h"
#include "Editor/PrefabInstancesPanel/Tools/MPrefabInstancesTool.h"
#include "Editor/ProblemsPanel/Tools/MProblemsTool.h"
#include "Editor/ProjectSettingsPanel/Tools/MProjectSettingsTool.h"
#include "Editor/ReferencesPanel/Libraries/LReferencesLibrary.h"
#include "Editor/ReferencesPanel/Tools/MReferencesTool.h"
#include "Editor/SceneDialogs/Tools/MSceneDialogsTool.h"
#include "Editor/Scripts/Tools/MScriptsTool.h"
#include "Editor/SharedPropertiesPanel/Libraries/LAssetValueTypesLibrary.h"
#include "Editor/SharedPropertiesPanel/Tools/MSharedPropertiesTool.h"
#include "Editor/SoundEditor/Objects/MSoundAssetEditor.h"
#include "Editor/SpriteEditor/Objects/MSpriteAssetEditor.h"
#include "Editor/StyleEditor/Objects/MStyleAssetEditor.h"
#include "Editor/Tasks/Tools/MTasksTool.h"
#include "Editor/TestsPanel/Tools/MTestsTool.h"
#include "Editor/Thumbnails/Tools/MAssetThumbnailsTool.h"
#include "Editor/ViewportPanel/Tools/MViewportTool.h"
#include "Editor/WidgetEditor/Objects/MWidgetAssetEditor.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetEditorRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MAssetValuesRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MEditorToolRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MGraphPaneRegistry.h"
#include "EditorFramework/EditorRegistries/Registries/MGraphViewRegistry.h"
#include "EditorFramework/EditorSettings/Types/FContentBrowserSettings.h"
#include "EditorFramework/EditorSettings/Types/FEditorSettings.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "Input/Types/FInputAssetTypes.h"
#include "Rendering/MaterialGraphs/Types/FMaterialGraph.h"
#include "World/Types/FWorldAssetTypes.h"

// The editor shell's one module class, where its own tools register their descs
class MEditorShellModule final : public MModule
{
public: // Functions
    void Register(MRegistries& Registries) override
    {
        MSettingRegistry& Settings = Registries.GetRegistry<MSettingRegistry>();
        Settings.Register<FEditorSettings>();
        Settings.Register<FContentBrowserSettings>();

        // The editor makes, updates and draws tools in this order and destroys them in reverse
        MEditorToolRegistry& Tools = Registries.GetRegistry<MEditorToolRegistry>();
        RegisterTool<MMainWindowTool>(Tools);
        RegisterTool<MEditorStatusBarTool>(Tools);
        RegisterTool<MCommandBarTool>(Tools);
        RegisterTool<MImportDialogTool>(Tools);
        RegisterTool<MSceneDialogsTool>(Tools);
        RegisterTool<MAutosaveTool>(Tools);
        RegisterTool<MAssetThumbnailsTool>(Tools);
        RegisterTool<MTasksTool>(Tools);
        RegisterTool<MCookingTool>(Tools);
        RegisterTool<MBuildsTool>(Tools);
        RegisterTool<MShareGameTool>(Tools);
        RegisterTool<MViewportTool>(Tools);
        RegisterTool<MOutlinerTool>(Tools);
        RegisterTool<MDetailsTool>(Tools);
        RegisterTool<MContentBrowserTool>(Tools);
        RegisterTool<MAssetTabsTool>(Tools);
        RegisterTool<MHistoryTool>(Tools);
        RegisterTool<MPlayChangesTool>(Tools);
        RegisterTool<MProblemsTool>(Tools);
        RegisterTool<MPrefabInstancesTool>(Tools);
        RegisterTool<MReferencesTool>(Tools);
        RegisterTool<MGraphViewsTool>(Tools);
        RegisterTool<MSharedPropertiesTool>(Tools);
        RegisterTool<MAudioMixerTool>(Tools);
        RegisterTool<MLightsTool>(Tools);
        RegisterTool<MPhysicsTool>(Tools);
        RegisterTool<MDebugDrawTool>(Tools);
        RegisterTool<MTestsTool>(Tools);
        RegisterTool<MProjectSettingsTool>(Tools);

        // Command files run last each frame, once the tasks advanced
        RegisterTool<MScriptsTool>(Tools);

        FGraphViewDesc References;
        References.Kind = LReferencesLibrary::GraphKind;
        References.Label = "References";
        References.Description = "What uses an asset, and what the asset uses. It is about an asset: its name, its path or its id";
        References.Make = &LReferencesLibrary::MakeGraph;
        Registries.GetRegistry<MGraphViewRegistry>().Register(MoveTemp(References));

        FGraphPaneDesc Previews;
        Previews.Id = "MaterialGraph.Previews";
        Previews.Kind = FMaterialGraph::AssetType;
        Previews.Create = [](IEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MGraphPane>
        {
            return MakeUnique<MMaterialPreviewPane>(Editor, Asset);
        };
        Registries.GetRegistry<MGraphPaneRegistry>().Register(MoveTemp(Previews));

        LEditorFieldsLibrary::RegisterOptions(Registries);
        LAssetValueTypesLibrary::Register(Registries.GetRegistry<MAssetValuesRegistry>());
        MAssetEditorRegistry& AssetEditors = Registries.GetRegistry<MAssetEditorRegistry>();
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
    static void RegisterTool(MEditorToolRegistry& Tools)
    {
        FEditorToolDesc Desc;
        Desc.Id = ToolType::ToolId;
        Desc.Create = [](IEditorContext& Editor) -> TUniquePtr<MEditorTool>
        {
            return MakeUnique<ToolType>(static_cast<MEditor&>(Editor));
        };
        Tools.Register(MoveTemp(Desc));
    }

    /** Registers EditorType as what a tab shows for the assets of Type */
    template <typename EditorType>
    static void RegisterAssetEditor(MAssetEditorRegistry& AssetEditors, FName Type)
    {
        FAssetEditorDesc Desc;
        Desc.Type = Type;
        Desc.Create = [](IEditorContext& Editor, FAssetId Asset) -> TUniquePtr<MAssetEditor>
        {
            return MakeUnique<EditorType>(static_cast<MEditor&>(Editor), Asset);
        };
        AssetEditors.Register(MoveTemp(Desc));
    }
};

IMPLEMENT_MODULE(MEditorShellModule)

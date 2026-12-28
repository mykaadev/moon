#include "Editor/ContentBrowserPanel/Tools/MContentBrowserTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Registries/MAssetRegistry.h"
#include "Authoring/SceneEditing/Objects/MSceneDocument.h"
#include "Core/Commands/Types/FCommandArguments.h"
#include "Editor/Common/Libraries/LAssetPlacementLibrary.h"
#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Objects/MUIContext.h"
#include "UI/Registries/MUIPanelRegistry.h"

MContentBrowserTool::MContentBrowserTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Widget(InEditor, Data)
{
    LContentBrowserLibrary::Start(Data, Editor);
    FUIPanelDesc Panel = FUIPanelDesc(FEditorPanels::ContentBrowser, "Content Browser");
    Panel.Group = FUIPanelGroups::Assets;
    Panel.bMainSection = true;
    Panel.MenuOrder = 10;
    Panel.ToggleCommand = "content.toggle";
    Panel.Icon = EUIIcon::Folder;
    Panel.DefaultDock = EUIDock::Bottom;
    Panel.bOpenByDefault = true;
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
    RegisterCommands();
}

void MContentBrowserTool::Update()
{
    WMenuListWidget::Notify(LContentBrowserLibrary::TakeFiles(Data, Editor));
}

void MContentBrowserTool::BrowseTo(FAssetId Id)
{
    LContentBrowserLibrary::BrowseTo(Data, Editor, Id);
}

void MContentBrowserTool::RegisterCommands()
{
    FCommandDesc ToggleCommand("content.toggle", "Content Browser");
    ToggleCommand.Category = "View";
    ToggleCommand.Description =
        "Opens the Content Browser and brings it to the front, or closes it when it is in front already.";
    ToggleCommand.Shortcut = "Ctrl Space";
    ToggleCommand.Run = [this](const FCommandArguments&)
    {
        return RunToggleContent();
    };
    RegisterCommand(MoveTemp(ToggleCommand));

    FCommandDesc BrowseCommand("content.browse", "Show in Content Browser");
    BrowseCommand.Category = "Asset";
    BrowseCommand.Description =
        "Shows an asset in the Content Browser, selected: the asset whose tab is in front, else the selected "
        "entity's, else the open prefab's.";
    BrowseCommand.Shortcut = "Ctrl B";
    BrowseCommand.Inputs.Add(FCommandInput::MakeOptional("asset", "asset",
        "The asset's name, its path in Content such as Meshes/Rover, or its id; left out, the one in front"));
    BrowseCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunBrowse(Arguments);
    };
    RegisterCommand(MoveTemp(BrowseCommand));

    FCommandDesc CopyIdCommand("asset.copyid", "Copy Asset Id");
    CopyIdCommand.Category = "Asset";
    CopyIdCommand.Description =
        "Puts an asset's id on the clipboard: the asset given, or the one selected in the Content Browser.";
    CopyIdCommand.Inputs.Add(FCommandInput::MakeOptional(
        "asset", "asset", "The asset's name, its path in Content, or its id; left out, the selected one"));
    CopyIdCommand.Run = [this](const FCommandArguments& Arguments)
    {
        return RunCopyAssetId(Arguments);
    };
    RegisterCommand(MoveTemp(CopyIdCommand));
}

TResult<FCommandResult> MContentBrowserTool::RunToggleContent()
{
    MUIContext& UI = Editor.GetApplication().GetUI();
    if (UI.IsPanelShown(FEditorPanels::ContentBrowser))
    {
        UI.GetPanels().SetOpen(FEditorPanels::ContentBrowser, false);
    }
    else
    {
        UI.FocusPanel(FEditorPanels::ContentBrowser);
    }
    return FCommandResult();
}

TResult<FAssetId> MContentBrowserTool::FindBrowseTarget() const
{
    if (const FAssetId Viewed = Editor.FindViewedAsset(); Viewed.IsValid())
    {
        return Viewed;
    }
    const MSceneDocument& Active = Editor.GetActiveFile();
    if (!Editor.GetSelection().IsValid() && Active.IsPrefab())
    {
        if (!Active.GetAssetId().IsValid())
        {
            return MakeError("{} is not imported yet; try again in a moment.", Active.GetName());
        }
        return Active.GetAssetId();
    }
    return LAssetPlacementLibrary::FindAssetOf(Editor.GetApplication(), Editor.GetSelection());
}

TResult<FCommandResult> MContentBrowserTool::RunBrowse(const FCommandArguments& Arguments)
{
    FString Asset;
    if (const FString* const Named = Arguments.FindArgument("asset"))
    {
        Asset = *Named;
    }
    else
    {
        const TResult<FAssetId> Target = FindBrowseTarget();
        ENGINE_RETURN_IF_ERROR(Target);
        Asset = Target->ToString();
    }
    const TResult<FAssetEntry> Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().Resolve(Asset);
    ENGINE_RETURN_IF_ERROR(Entry);
    Editor.GetApplication().GetUI().FocusPanel(FEditorPanels::ContentBrowser);
    BrowseTo(Entry->Id);
    return FCommandResult(FString::Format("Showing {} in the Content Browser.", MAssetRegistry::GetDisplayName(*Entry)));
}

TResult<FCommandResult> MContentBrowserTool::RunCopyAssetId(const FCommandArguments& Arguments)
{
    FAssetId Id = Data.Selected;
    if (const FString* const Asset = Arguments.FindArgument("asset"))
    {
        const TResult<FAssetEntry> Entry = Editor.GetApplication().GetSubsystem<MAssetRegistry>().Resolve(*Asset);
        ENGINE_RETURN_IF_ERROR(Entry);
        Id = Entry->Id;
    }
    if (!Id.IsValid())
    {
        return MakeError("Select an asset in the Content Browser, or give --asset.");
    }
    LUILibrary::CopyToClipboard(Id.ToString());
    return FCommandResult("Copied the asset's id.");
}

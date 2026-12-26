#include "Editor/ContentBrowserPanel/Tools/MContentBrowserTool.h"

#include "Editor/ContentBrowserPanel/Libraries/LContentBrowserLibrary.h"
#include "Editor/Objects/MEditor.h"
#include "EditorFramework/Menus/Widgets/WMenuListWidget.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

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
}

void MContentBrowserTool::Update()
{
    WMenuListWidget::Notify(LContentBrowserLibrary::TakeFiles(Data, Editor));
}

void MContentBrowserTool::BrowseTo(FAssetId Id)
{
    LContentBrowserLibrary::BrowseTo(Data, Editor, Id);
}

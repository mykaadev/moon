#include "Editor/ProjectSettingsPanel/Tools/MProjectSettingsTool.h"

#include "Editor/Objects/MEditor.h"
#include "Editor/ProjectSettingsPanel/Libraries/LProjectSettingsLibrary.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"

MProjectSettingsTool::MProjectSettingsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Widget(InEditor, Data)
{
    LProjectSettingsLibrary::RegisterCommands(*this, Data, Editor);
    FUIPanelDesc Panel = FUIPanelDesc(FEditorPanels::ProjectSettings, "Settings");
    Panel.Group = FUIPanelGroups::Editor;
    Panel.bMainSection = true;
    Panel.bListed = false;
    Panel.Icon = EUIIcon::Settings;
    Panel.DefaultDock = EUIDock::Center;
    Panel.DefaultSize = FVector2(960.0f, 640.0f);
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

#include "Editor/ReferencesPanel/Tools/MReferencesTool.h"

#include "Editor/Objects/MEditor.h"
#include "Editor/ReferencesPanel/Libraries/LReferencesLibrary.h"

MReferencesTool::MReferencesTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Widget(InEditor, Data)
{
    LReferencesLibrary::RegisterCommands(*this, Data, Editor);
    FUIPanelDesc Panel(FEditorPanels::References, "Reference Viewer");
    Panel.Group = FUIPanelGroups::Editor;
    Panel.Icon = EUIIcon::Link;
    Panel.DefaultDock = EUIDock::Bottom;
    Panel.DefaultSize = FVector2(1100.0f, 520.0f);
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

#include "Editor/SharedPropertiesPanel/Tools/MSharedPropertiesTool.h"

#include "Editor/Objects/MEditor.h"
#include "Editor/SharedPropertiesPanel/Libraries/LSharedPropertiesLibrary.h"

MSharedPropertiesTool::MSharedPropertiesTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Widget(InEditor, Data)
{
    LSharedPropertiesLibrary::RegisterCommands(*this, Data, Editor);
    FUIPanelDesc Panel(FEditorPanels::SharedProperties, "Shared Properties");
    Panel.Group = FUIPanelGroups::Editor;
    Panel.Icon = EUIIcon::Layers;
    Panel.DefaultSize = FVector2(400.0f, 480.0f);
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

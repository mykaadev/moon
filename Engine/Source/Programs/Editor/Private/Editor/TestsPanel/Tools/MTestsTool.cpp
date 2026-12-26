#include "Editor/TestsPanel/Tools/MTestsTool.h"

#include "Editor/Objects/MEditor.h"
#include "Editor/Tasks/Tools/MTasksTool.h"
#include "Editor/TestsPanel/Libraries/LTestsLibrary.h"
#include "ProjectBuild/Objects/MProjectBuildTask.h"
#include "Rendering/Assets/ATextureAsset.h"

MTestsTool::MTestsTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Widget(InEditor, Data)
{
    LTestsLibrary::RegisterCommands(*this, Data, Editor);
    FUIPanelDesc Panel(FEditorPanels::Tests, "Tests");
    Panel.Group = FUIPanelGroups::Debug;
    Panel.Icon = EUIIcon::CircleCheck;
    Panel.DefaultDock = EUIDock::Bottom;
    Panel.DefaultSize = FVector2(900.0f, 420.0f);
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

MTestsTool::~MTestsTool()
{
    LTestsLibrary::Stop(Data);
    Editor.GetTool<MTasksTool>().Remove(Data.TaskId);
}

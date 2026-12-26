#include "Editor/OutlinerPanel/Tools/MOutlinerTool.h"

#include "Editor/Objects/MEditor.h"
#include "Editor/OutlinerPanel/Libraries/LOutlinerLibrary.h"
#include "Editor/SceneDialogs/Tools/MSceneDialogsTool.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "UI/Libraries/LUILibrary.h"

MOutlinerTool::MOutlinerTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Widget(InEditor, Data)
{
    LOutlinerLibrary::RegisterCommands(*this, Data, Editor);
    FUIPanelDesc OutlinerPanel = FUIPanelDesc(FEditorPanels::Outliner, "Outliner");
    OutlinerPanel.bSceneOnly = true;
    OutlinerPanel.OldIds = {"Level.Outliner"};
    OutlinerPanel.Group = FUIPanelGroups::Scene;
    OutlinerPanel.bMainSection = true;
    OutlinerPanel.MenuOrder = 20;
    OutlinerPanel.Icon = EUIIcon::Box;
    OutlinerPanel.DefaultDock = EUIDock::RightTop;
    OutlinerPanel.bOpenByDefault = true;
    OutlinerPanel.bEdgeToEdge = true;
    OutlinerPanel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(OutlinerPanel));

    FUIPanelDesc ScenesPanel = FUIPanelDesc(FEditorPanels::Scenes, "Scenes");
    ScenesPanel.OldIds = {"Level.Scenes"};
    ScenesPanel.Group = FUIPanelGroups::Scene;
    ScenesPanel.bMainSection = true;
    ScenesPanel.bListed = false;
    ScenesPanel.Icon = EUIIcon::Map;
    ScenesPanel.DefaultDock = EUIDock::RightTop;
    ScenesPanel.Draw = [this]()
    {
        DrawScenes();
    };
    RegisterPanel(MoveTemp(ScenesPanel));
}

void MOutlinerTool::DrawScenes()
{
    // The project's scenes: the open one marked; a click opens one
    const TArray<FSceneChoice> Scenes = Editor.GetTool<MSceneDialogsTool>().GetScenes();
    const bool bCanChange = LOutlinerLibrary::CanChangeScene(Editor);
    LUILibrary::TextInFont(LOutlinerLibrary::DescribeScenes(Scenes), EUIFont::Small, EUITone::Faint);
    for (const FSceneChoice& Scene : Scenes)
    {
        const bool bPicked = LUILibrary::MenuItem(Scene.Name, Scene.bOpen ? "open" : "", Scene.bOpen, bCanChange);
        LUILibrary::Tooltip(Scene.Path);
        if (bPicked)
        {
            LOutlinerLibrary::OpenScene(Editor, Scene.Id);
        }
    }
    if (const FStringView Note = LOutlinerLibrary::GetScenesNote(Editor); !Note.IsEmpty())
    {
        LUILibrary::Text(Note, EUITone::Faint);
    }
    LUILibrary::Space(4.0f);
    if (LUILibrary::Button("New Scene", EUIButton::Ghost, EUIIcon::Plus))
    {
        (void)Editor.GetTool<MSceneDialogsTool>().New();
    }
    LUILibrary::Tooltip("New Scene (Ctrl N)\nStarts an empty scene, and asks first when work would be lost.");
    LUILibrary::SameLine();
    if (LUILibrary::Button("Save Scene As\xE2\x80\xA6", EUIButton::Ghost))
    {
        Editor.GetTool<MSceneDialogsTool>().ShowSaveAs();
    }
    LUILibrary::Tooltip("Save Scene As\nAsks for a new name and saves the open scene under it.");
}

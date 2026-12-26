#include "Editor/ViewportPanel/Tools/MViewportTool.h"

#include "Application/Objects/MApplication.h"
#include "Assets/Objects/MAssetLoader.h"
#include "Editor/Objects/MEditor.h"
#include "Editor/ViewportPanel/Libraries/LViewportLibrary.h"
#include "EditorFramework/Panels/Types/FEditorPanels.h"
#include "Rendering/Assets/ATextureAsset.h"
#include "Rendering/Objects/MRenderer.h"
#include "Rendering/Objects/MWorldRenderer.h"
#include "Rendering/Subsystems/SRenderAssetsSubsystem.h"

MViewportTool::MViewportTool(MEditor& InEditor)
    : MEditorTool(InEditor), Editor(InEditor), Widget(InEditor, Data, PaneRenders, DrawnPanes, Marks)
{
    MApplication& Application = Editor.GetApplication();
    WorldRenderer = MakeUnique<MWorldRenderer>(Application.GetSubsystem<SRenderAssetsSubsystem>(), Application.GetSubsystem<MAssetLoader>(), Application.GetSubsystem<MRenderer>());
    LViewportLibrary::Start(*this, Data, Editor);
    FUIPanelDesc Panel = FUIPanelDesc(FEditorPanels::Viewport, "Viewport");
    Panel.OldIds = {"Level.Viewport"};
    Panel.Group = FUIPanelGroups::Scene;
    Panel.bMainSection = true;
    Panel.bListed = false;
    Panel.Icon = EUIIcon::Map;
    Panel.DefaultDock = EUIDock::Center;
    Panel.bOpenByDefault = true;
    Panel.bCanClose = false;
    Panel.bPassesKeys = true;
    Panel.bShowsScene = true;
    Panel.Draw = [this]()
    {
        Widget.Draw();
    };
    RegisterPanel(MoveTemp(Panel));
}

MViewportTool::~MViewportTool()
{
    LViewportLibrary::Stop(Editor);
    PaneRenders.Clear();
    for (TUniquePtr<ATextureAsset>& Texture : BadgeTextures)
    {
        Texture.Reset();
    }
    BadgeTextureSize = 0;
    WorldRenderer.Reset();
}

FVector MViewportTool::GetViewCenter() const
{
    return LViewportLibrary::GetViewCenter(Data);
}

void MViewportTool::SetTool(EViewportTool Tool)
{
    LViewportLibrary::SetTool(Data, Tool);
}

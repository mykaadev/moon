#include "UI/MUIContext.h"

#include "UI/Library/FUIDockTrees.h"
#include "UI/Library/FUIImGui.h"

#include <imgui_internal.h>

void MUIContext::BuildLayout(const FUILayout& Layout, uint32 DockSpaceId)
{
    UnknownFloating.Clear();
    PlacedPanels.Clear();
    PendingFloating.Clear();
    PendingMoves.Clear();

    // The panels the layout names open; other panels open as their description wants
    Panels.ResetState();
    TArray<FName> Docked;
    TArray<FName> ActiveTabs;
    FUIDockTrees::Build(Layout, DockSpaceId, Panels, GetScale(), Docks, Docked, ActiveTabs);
    for (const FName Id : Docked)
    {
        Panels.SetOpen(Id, true);
        PlacedPanels.Add(Id);
    }
    for (const FUILayoutFloating& Floating : Layout.Floating)
    {
        const FUIPanel* const FloatingPanel = FindPanel(FName::FromRuntime(Floating.Panel));
        if (FloatingPanel == nullptr)
        {
            UnknownFloating.Add(Floating);
            continue;
        }
        Panels.SetOpen(FloatingPanel->Desc.Id, true);
        PendingFloating.Add(FloatingPanel->Desc.Id, Floating);
        PlacedPanels.Add(FloatingPanel->Desc.Id);
    }

    // A layout that lists open panels has the last word, except over panels to focus
    Panels.LoadState(Layout.Panels);
    for (const FName Id : PanelsToFocus)
    {
        Panels.SetOpen(Id, true);
    }
    for (const FName Tab : ActiveTabs)
    {
        if (Panels.IsOpen(Tab))
        {
            PanelsToFocus.Add(Tab);
        }
    }
}

FUILayout MUIContext::CaptureLayout() const
{
    FUILayout Layout;
    Layout.Name = CurrentLayout.Name;
    Layout.bModified = CurrentLayout.bModified;
    Layout.Panels = Panels.SaveState();
    if (!bDockTreeBuilt || !FUIDockTrees::Capture(Docks, GetDockSpaceId(), GetScale(), Layout))
    {
        FUILayout Known = CurrentLayout;
        Known.Panels = Layout.Panels;
        return Known;
    }

    // A maximized window is kept with the place it goes back to
    const ImVec2 Origin = ImGui::GetMainViewport()->Pos;
    for (FUILayoutFloating& Floating : Layout.Floating)
    {
        const FUIPanel* const Panel = FindPanel(FName::FromRuntime(Floating.Panel));
        const FUIWindowState* const State = Panel != nullptr ? WindowStates.Find(ImHashStr(FUIDockTrees::GetWindowName(Panel->Desc).GetCStr())) : nullptr;
        if (State != nullptr && State->Size == EUIWindowSize::Maximized)
        {
            Floating.Position = (State->Position - FUIImGui::FromVec2(Origin)) / GetScale();
            Floating.Size = State->Extent / GetScale();
        }
    }
    for (const FUILayoutFloating& Floating : UnknownFloating)
    {
        Layout.Floating.Add(Floating);
    }
    return Layout;
}

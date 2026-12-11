#include "UI/MUIContext.h"

#include "UI/Library/FUIDockTrees.h"

void MUIContext::BuildLayout(const FUILayout& Layout, uint32 DockSpaceId)
{
    UnknownFloating.Clear();
    PlacedPanels.Clear();
    PendingFloating.Clear();
    PendingMoves.Clear();

    // The panels that the layout names open; the panels it does not name open as their description wants
    Panels.ResetState();
    TArray<FString> Docked;
    TArray<FString> ActiveTabs;
    FUIDockTrees::Build(Layout, DockSpaceId, Panels, GetScale(), Docks, Docked, ActiveTabs);
    for (const FString& Id : Docked)
    {
        Panels.SetOpen(FName::FromRuntime(Id), true);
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
        PendingFloating.Add(FString(FloatingPanel->Desc.Id.GetText()), Floating);
        PlacedPanels.Add(FString(FloatingPanel->Desc.Id.GetText()));
    }

    // A layout that lists which panels are open has the last word, except over panels asked to come to the front
    Panels.LoadState(Layout.Panels);
    for (const FString& Id : PanelsToFocus)
    {
        Panels.SetOpen(FName::FromRuntime(Id), true);
    }
    for (const FString& Tab : ActiveTabs)
    {
        if (Panels.IsOpen(FName::FromRuntime(Tab)))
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
    for (const FUILayoutFloating& Floating : UnknownFloating)
    {
        Layout.Floating.Add(Floating);
    }
    return Layout;
}

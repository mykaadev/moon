#include "UI/MUIContext.h"

#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUILayouts.h"
#include "UI/Widgets/SUI.h"

#include <imgui_internal.h>

void MUIContext::SetPanelsVisible(bool bVisible)
{
    bPanelsVisible = bVisible;
}

const FUIPanel* MUIContext::FindPanel(FStringView Id) const
{
    return Panels.GetPanels().FindByPredicate([Id](const FUIPanel& Panel)
    { return Panel.Desc.HasId(Id); });
}

void MUIContext::FocusPanel(FStringView Id)
{
    // A panel that registers later opens in front
    const FUIPanel* const Panel = FindPanel(Id);
    if (Panel == nullptr)
    {
        PanelsToFocus.Add(FString(Id));
        return;
    }

    // A closed panel opens where it was; when that place is gone, at its default dock
    if (!Panel->bOpen && bDockTreeBuilt)
    {
        const ImGuiWindow* const Window = ImGui::FindWindowByName(GetWindowName(Panel->Desc).GetCStr());
        if (Window != nullptr && Window->DockId != 0 && ImGui::DockBuilderGetNode(Window->DockId) == nullptr)
        {
            MovePanel(Id, Panel->Desc.DefaultDock);
        }
    }
    Panels.SetOpen(Id, true);
    PanelsToFocus.Add(FString(Id));
}

bool MUIContext::IsPanelInFront(FStringView Id) const
{
    const FUIPanel* const Panel = FindPanel(Id);
    if (Panel == nullptr || !Panel->bOpen)
    {
        return false;
    }
    const ImGuiWindow* const Window = ImGui::FindWindowByName(GetWindowName(Panel->Desc).GetCStr());
    if (Window == nullptr)
    {
        return false;
    }
    return Window->DockNode == nullptr ? !Window->Collapsed : Window->DockNode->VisibleWindow == Window;
}

void MUIContext::MovePanel(FStringView Id, EUIDock Dock)
{
    PendingMoves.Add(FString(Id), Dock);
}

void MUIContext::DrawPanels()
{
    const ImGuiID DockSpaceId = GetDockSpaceId();
    BuildPendingLayout(DockSpaceId);
    PlacePanels(DockSpaceId);
    ImGui::DockSpaceOverViewport(DockSpaceId, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);

    // By index: a panel's drawing may register more panels
    const TArray<FUIPanel>& List = Panels.GetPanels();
    for (int32 Index = 0; Index < List.Num(); ++Index)
    {
        if (List[Index].bOpen)
        {
            DrawPanel(List[Index]);
        }
    }
    UpdateLayoutModified();
}

void MUIContext::BuildPendingLayout(uint32 DockSpaceId)
{
    // Changes to the dock tree go before the dock space is drawn in this frame
    if (!bDockTreeBuilt && !PendingLayout.IsSet())
    {
        TResult<FUILayout> Default = FUILayouts::Find(DefaultLayoutName, GetSavedLayoutDirectory());
        PendingLayout = Default.IsOk() ? Default.StealValue() : FUILayout();

        // The panels the user opened and closed last time win over the layout's lists; without that, the layout's lists decide
        if (Panels.HasSavedState() || !Default.IsOk())
        {
            PendingLayout->Panels = Panels.SaveState();
        }
        LayoutName = Default.IsOk() ? DefaultLayoutName : FString("Default");
    }
    if (!PendingLayout.IsSet())
    {
        return;
    }
    BuildLayout(PendingLayout.GetValue(), DockSpaceId);
    PendingLayout.Reset();
    bDockTreeBuilt = true;
    FramesSinceLayoutBuilt = 0;
    LayoutBaseline.Clear();
    bSettingsDirty = true;
}

void MUIContext::DrawPanel(const FUIPanel& Panel)
{
    const FUIPanelDesc& Desc = Panel.Desc;
    ImGui::SetNextWindowSize(ImVec2(320.0f * GetScale(), 240.0f * GetScale()), ImGuiCond_FirstUseEver);
    PlaceFloatingPanel(Desc);
    const bool bFocus = PanelsToFocus.Contains(Desc.Id);
    if (bFocus)
    {
        ImGui::SetNextWindowFocus();
    }

    // Docking places windows through their settings, which live in memory only. A tab is only
    // its title: the tab menu and the Window menu close panels, so there are no close buttons,
    // no tab-list button and no collapse arrow
    ImGuiWindowClass Class;
    Class.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_NoWindowMenuButton | ImGuiDockNodeFlags_NoCloseButton;
    ImGui::SetNextWindowClass(&Class);
    const ImGuiWindowFlags Flags = ImGuiWindowFlags_NoCollapse | (Desc.bPassesKeys ? ImGuiWindowFlags_NoNavInputs : ImGuiWindowFlags_None);
    if (Desc.bEdgeToEdge)
    {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, ImGui::GetStyle().WindowPadding.y));
    }
    const bool bVisible = ImGui::Begin(GetWindowName(Desc).GetCStr(), nullptr, Flags);
    if (Desc.bEdgeToEdge)
    {
        ImGui::PopStyleVar();
    }

    // A new window takes focus before docking moves it, so ask again after its first frame
    if (bFocus && !ImGui::IsWindowAppearing())
    {
        PanelsToFocus.Remove(Desc.Id);
    }
    DrawTabMenu(Panel);
    if (bVisible && Desc.Draw)
    {
        ImGui::PushItemWidth(FUIImGui::FillWidth);
        Desc.Draw();
        ImGui::PopItemWidth();
    }
    ImGui::End();
}

void MUIContext::PlaceFloatingPanel(const FUIPanelDesc& Desc)
{
    // Setting the position takes a docked window out of its dock. A floating panel stays inside the window
    const FUILayoutFloating* const Floating = PendingFloating.Find(Desc.Id);
    if (Floating == nullptr)
    {
        return;
    }
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    const ImVec2 Size(FMath::Min(Floating->Size.X * GetScale(), Viewport->WorkSize.x), FMath::Min(Floating->Size.Y * GetScale(), Viewport->WorkSize.y));
    const ImVec2 Position(
        FMath::Clamp(Viewport->Pos.x + Floating->Position.X * GetScale(), Viewport->WorkPos.x, Viewport->WorkPos.x + Viewport->WorkSize.x - Size.x),
        FMath::Clamp(Viewport->Pos.y + Floating->Position.Y * GetScale(), Viewport->WorkPos.y, Viewport->WorkPos.y + Viewport->WorkSize.y - Size.y));
    ImGui::SetNextWindowPos(Position, ImGuiCond_Always);
    ImGui::SetNextWindowSize(Size, ImGuiCond_Always);
    PendingFloating.Remove(Desc.Id);
}

void MUIContext::PlacePanels(uint32 DockSpaceId)
{
    PlaceNewPanels(DockSpaceId);
    for (const auto& [Id, Dock] : PendingMoves)
    {
        const FUIPanel* const Panel = FindPanel(Id);
        if (Panel == nullptr)
        {
            continue;
        }
        Panels.SetOpen(Id, true);
        PanelsToFocus.Add(Id);
        if (Dock == EUIDock::Floating)
        {
            const FVector2 Size{360.0f, 260.0f};
            PendingFloating.Add(Id, FUILayoutFloating{Id, GetFloatPosition(Panel->Desc, Size), Size});
        }
        else
        {
            ImGui::DockBuilderDockWindow(GetWindowName(Panel->Desc).GetCStr(), EnsureDockNode(DockSpaceId, Dock));
        }
    }
    PendingMoves.Clear();
}

void MUIContext::PlaceNewPanels(uint32 DockSpaceId)
{
    // Panels that the layout does not place go where the layout keeps their id, or else to their default dock, once
    for (const FUIPanel& Panel : Panels.GetPanels())
    {
        if (PlacedPanels.Contains(Panel.Desc.Id))
        {
            continue;
        }
        PlacedPanels.Add(Panel.Desc.Id);
        if (const uint32 KeptNode = TakeKeptNode(Panel.Desc); KeptNode != 0)
        {
            ImGui::DockBuilderDockWindow(GetWindowName(Panel.Desc).GetCStr(), KeptNode);
        }
        else if (Panel.Desc.DefaultDock != EUIDock::Floating)
        {
            ImGui::DockBuilderDockWindow(GetWindowName(Panel.Desc).GetCStr(), EnsureDockNode(DockSpaceId, Panel.Desc.DefaultDock));
        }
    }
}

uint32 MUIContext::TakeKeptNode(const FUIPanelDesc& Desc)
{
    for (auto& [Node, Tabs] : UnknownTabs)
    {
        const int32 Index = Tabs.IndexOfByPredicate([&Desc](const FString& Tab)
        { return Desc.HasId(Tab); });
        if (Index != IndexNone && ImGui::DockBuilderGetNode(Node) != nullptr)
        {
            Tabs.RemoveAt(Index);
            return Node;
        }
    }
    return 0;
}

FVector2 MUIContext::GetFloatPosition(const FUIPanelDesc& Desc, FVector2 Size) const
{
    // A little below where the panel was, or in the middle of the window
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    if (const ImGuiWindow* const Window = ImGui::FindWindowByName(GetWindowName(Desc).GetCStr()))
    {
        return FUIImGui::FromVec2(ImVec2(Window->Pos.x - Viewport->Pos.x, Window->Pos.y - Viewport->Pos.y)) / GetScale() + FVector2{24.0f, 24.0f};
    }
    return FUIImGui::FromVec2(Viewport->WorkSize) / GetScale() * 0.5f - Size * 0.5f;
}

void MUIContext::DrawTabMenu(const FUIPanel& Panel)
{
    // Right after Begin, the last item is the panel's tab or title bar, and the current window is the panel's
    const ImGuiDockNode* const DockNode = ImGui::GetWindowDockNode();
    // The menu's window takes the border while it begins
    ImGui::PushStyleColor(ImGuiCol_Border, FUIImGui::ToVec4(Style.Colors.PopupLine));
    const bool bMenuOpen = ImGui::BeginPopupContextItem("##TabMenu");
    ImGui::PopStyleColor();
    if (!bMenuOpen)
    {
        return;
    }
    const FString Id = Panel.Desc.Id;
    const TOptional<EUIDock> Dock = GetPanelDock(Panel.Desc);
    const bool bHasOtherTabs = DockNode != nullptr && DockNode->Windows.Size > 1;
    const auto IsAt = [&Dock](EUIDock Place)
    {
        return Dock.IsSet() && Dock.GetValue() == Place;
    };

    {
        const SUIFontScope Scope(EUIFont::Small);
        SUI::Text(Panel.Desc.Title, EUITone::Faint);
    }
    if (SUI::MenuItem("Close", "", false, Panel.Desc.bCanClose))
    {
        Panels.SetOpen(Id, false);
    }
    if (SUI::MenuItem("Close Other Tabs", "", false, bHasOtherTabs))
    {
        CloseOtherTabs(Id, DockNode->ID);
    }
    SUI::Separator();
    if (SUI::MenuItem("Move to Left", "", false, !IsAt(EUIDock::Left)))
    {
        MovePanel(Id, EUIDock::Left);
    }
    if (SUI::MenuItem("Move to Right", "", false, !IsAt(EUIDock::Right) && !IsAt(EUIDock::RightBottom)))
    {
        MovePanel(Id, EUIDock::RightBottom);
    }
    if (SUI::MenuItem("Move to Bottom", "", false, !IsAt(EUIDock::Bottom)))
    {
        MovePanel(Id, EUIDock::Bottom);
    }
    if (SUI::MenuItem("Float", "", false, !IsAt(EUIDock::Floating)))
    {
        MovePanel(Id, EUIDock::Floating);
    }
    SUI::Separator();
    if (SUI::MenuItem("Reset to Default Place", "", false, !IsAt(Panel.Desc.DefaultDock)))
    {
        MovePanel(Id, Panel.Desc.DefaultDock);
    }
    ImGui::EndPopup();
}

void MUIContext::CloseOtherTabs(FStringView Id, uint32 DockId)
{
    for (const FUIPanel& Other : Panels.GetPanels())
    {
        const ImGuiWindow* const Window = ImGui::FindWindowByName(GetWindowName(Other.Desc).GetCStr());
        if (Other.Desc.Id != Id && Other.bOpen && Other.Desc.bCanClose && Window != nullptr && Window->DockId == DockId)
        {
            Panels.SetOpen(Other.Desc.Id, false);
        }
    }
}

TOptional<EUIDock> MUIContext::GetPanelDock(const FUIPanelDesc& Desc) const
{
    const ImGuiWindow* const Window = ImGui::FindWindowByName(GetWindowName(Desc).GetCStr());
    if (Window == nullptr)
    {
        return {};
    }
    if (Window->DockNode == nullptr && Window->DockId == 0)
    {
        return EUIDock::Floating;
    }
    for (int32 Slot = 0; Slot < DockNodes.Num(); ++Slot)
    {
        if (DockNodes[Slot] != 0 && DockNodes[Slot] == Window->DockId)
        {
            return static_cast<EUIDock>(Slot);
        }
    }
    return {};
}

bool MUIContext::IsPanelShown(FStringView Id) const
{
    const FUIPanel* const Panel = FindPanel(Id);
    if (Panel == nullptr || !Panel->bOpen)
    {
        return false;
    }
    const ImGuiWindow* const Window = ImGui::FindWindowByName(GetWindowName(Panel->Desc).GetCStr());
    return Window != nullptr && (Window->DockIsActive ? Window->DockTabIsVisible : Window->Active);
}

FString MUIContext::GetWindowName(const FUIPanelDesc& Desc)
{
    // The part after ### is the window's identity, so the title before it may change, as a count does
    const int32 Count = Desc.GetCount ? Desc.GetCount() : 0;
    return Count > 0 ? FString::Format("{}  {}###{}", Desc.Title, Count, Desc.Id) : FString::Format("{}###{}", Desc.Title, Desc.Id);
}

FStringView MUIContext::GetPanelId(FStringView WindowName)
{
    const int32 Separator = WindowName.Find("###");
    return Separator == IndexNone ? FStringView() : WindowName.RightChop(Separator + 3);
}

FVector2 SUI::GetCentralPosition()
{
    const MUIContext& Context = MUIContext::Get();
    if (Context.bPanelsVisible && Context.bDockTreeBuilt && Context.Panels.HasOpenPanels())
    {
        if (const ImGuiDockNode* const Central = ImGui::DockBuilderGetCentralNode(MUIContext::GetDockSpaceId()))
        {
            return FUIImGui::FromVec2(Central->Pos);
        }
    }
    return GetWorkPosition();
}

FVector2 SUI::GetCentralSize()
{
    const MUIContext& Context = MUIContext::Get();
    if (Context.bPanelsVisible && Context.bDockTreeBuilt && Context.Panels.HasOpenPanels())
    {
        if (const ImGuiDockNode* const Central = ImGui::DockBuilderGetCentralNode(MUIContext::GetDockSpaceId()))
        {
            return FUIImGui::FromVec2(Central->Size);
        }
    }
    return GetWorkSize();
}

uint32 MUIContext::GetDockSpaceId()
{
    return ImHashStr("MoonDockSpace");
}

#include "UI/Objects/MUIContext.h"

#include "Core/Profiling/Objects/MTraceScope.h"
#include "UI/Libraries/LUIDockTreesLibrary.h"
#include "UI/Libraries/LUIImGuiLibrary.h"
#include "UI/Libraries/LUILayoutsLibrary.h"
#include "UI/Libraries/LUILibrary.h"
#include "UI/Widgets/WUIWindowBarWidget.h"

#include <imgui_internal.h>

void MUIContext::SetPanelsVisible(bool bVisible)
{
    bPanelsVisible = bVisible || bPanelsKeptShown;
}

void MUIContext::KeepPanelsShown(bool bKeep)
{
    bPanelsKeptShown = bKeep;
    bPanelsVisible = bPanelsVisible || bKeep;
}

const FUIPanel* MUIContext::FindPanel(FName Id) const
{
    return Panels.FindPanel(Id);
}

void MUIContext::FocusPanel(FName Id)
{
    // A panel that registers later opens in front
    const FUIPanel* const Panel = FindPanel(Id);
    if (Panel == nullptr)
    {
        PanelsToFocus.Add(Panels.KeepId(Id));
        return;
    }

    // Opening a panel to show something is no layout change
    if (!Panel->bOpen && !CurrentLayout.bModified)
    {
        FramesSinceLayoutBuilt = 0;
        LayoutBaseline.Clear();
    }

    // A closed panel opens where it was; when that place is gone, it floats
    if (!Panel->bOpen && bDockTreeBuilt)
    {
        const ImGuiWindow* const Window = ImGui::FindWindowByName(LUIDockTreesLibrary::GetWindowName(Panel->Desc).GetCStr());
        const bool bDocks = Panel->Desc.bDocument || Panel->Desc.bDocksWhenOpened;
        const bool bPlaceGone =
            Window != nullptr && Window->DockId != 0 && ImGui::DockBuilderGetNode(Window->DockId) == nullptr;
        const bool bFirst = Panel->Desc.bDocksWhenOpened && Window == nullptr && PendingFloating.Contains(Panel->Desc.Id);
        if (bPlaceGone || bFirst)
        {
            MovePanel(Id, bDocks ? Panel->Desc.DefaultDock : EUIDock::Floating);
        }
    }
    Panels.SetOpen(Id, true);
    PanelsToFocus.Add(Panel->Desc.Id);
    if (IsInMiddle(Panel->Desc))
    {
        MiddleFront = Panel->Desc.Id;
    }
}

bool MUIContext::IsPanelInFront(FName Id) const
{
    const FUIPanel* const Panel = FindPanel(Id);
    if (Panel == nullptr || !Panel->bOpen)
    {
        return false;
    }
    if (IsSteppedAside(Panel->Desc))
    {
        return false;
    }
    if (MiddleOrder.Contains(Panel->Desc.Id))
    {
        return true;
    }
    const ImGuiWindow* const Window = ImGui::FindWindowByName(LUIDockTreesLibrary::GetWindowName(Panel->Desc).GetCStr());
    if (Window == nullptr)
    {
        return false;
    }
    return Window->DockNode == nullptr ? !Window->Collapsed : Window->DockNode->VisibleWindow == Window;
}

TArray<FName> MUIContext::GetDocumentPanels() const
{
    TArray<FName> Ids;
    for (const FName Id : MiddleOrder)
    {
        if (const FUIPanel* const Panel = FindPanel(Id); Panel != nullptr && Panel->bOpen)
        {
            Ids.Add(Id);
        }
    }
    return Ids;
}

FName MUIContext::FindFocusedPanel() const
{
    const ImGuiWindow* const Focused = ImGui::GetCurrentContext()->NavWindow;
    if (Focused == nullptr)
    {
        return {};
    }
    const FUIPanel* const Found = Panels.GetPanels().FindByPredicate([Name = FStringView(Focused->RootWindow->Name)](const FUIPanel& Panel)
    {
        return Panel.bOpen && LUIDockTreesLibrary::GetWindowName(Panel.Desc) == Name;
    });
    return Found != nullptr ? Found->Desc.Id : FName();
}

FName MUIContext::GetFrontDocumentPanel() const
{
    return MiddleOrder.Contains(MiddleFront) ? MiddleFront : FName();
}

bool MUIContext::IsInMiddle(const FUIPanelDesc& Desc) const
{
    const ImGuiDockNode* const Central = ImGui::DockBuilderGetCentralNode(GetDockSpaceId());
    if (Central == nullptr || PendingFloating.Contains(Desc.Id))
    {
        return false;
    }

    // A window keeps its dock's id while it is not drawn, so the documents behind the front one stay there
    const ImGuiWindow* const Window = ImGui::FindWindowByName(LUIDockTreesLibrary::GetWindowName(Desc).GetCStr());
    return Window != nullptr ? Window->DockId == Central->ID : Desc.DefaultDock == EUIDock::Center;
}

bool MUIContext::IsSteppedAside(const FUIPanelDesc& Desc) const
{
    // Another document in front of the scene takes the room of the panels about the scene; the list is this frame's
    if (Desc.bSceneOnly)
    {
        const FUIPanel* const Front = FindPanel(MiddleFront);
        if (Front != nullptr && !Front->Desc.bShowsScene && MiddleOrder.Contains(MiddleFront))
        {
            return true;
        }
    }
    return Desc.Id != MiddleFront && MiddleOrder.Contains(Desc.Id);
}

void MUIContext::UpdateMiddle()
{
    TArray<FName> Order;
    for (const FName Id : MiddleOrder)
    {
        if (const FUIPanel* const Panel = FindPanel(Id); Panel != nullptr && Panel->bOpen && IsInMiddle(Panel->Desc))
        {
            Order.Add(Id);
        }
    }
    // A panel that comes into the area later opens in front, as a new tab would
    const bool bStarted = !MiddleOrder.IsEmpty();
    for (const FUIPanel& Panel : Panels.GetPanels())
    {
        if (Panel.bOpen && !Order.Contains(Panel.Desc.Id) && IsInMiddle(Panel.Desc))
        {
            Order.Add(Panel.Desc.Id);
            MiddleFront = bStarted ? Panel.Desc.Id : MiddleFront;
        }
    }
    MiddleOrder = MoveTemp(Order);
    if (!MiddleOrder.Contains(MiddleFront))
    {
        MiddleFront = MiddleOrder.IsEmpty() ? FName() : MiddleOrder[0];
    }
}

TOptional<FVector2> MUIContext::FindPanelOrigin(FName Id) const
{
    if (!IsPanelInFront(Id))
    {
        return {};
    }
    return LUIImGuiLibrary::FromVec2(ImGui::FindWindowByName(LUIDockTreesLibrary::GetWindowName(FindPanel(Id)->Desc).GetCStr())->Pos);
}

FName MUIContext::FindPanelInFrontOf(FName Id) const
{
    const FUIPanel* const Panel = FindPanel(Id);
    const ImGuiWindow* const Window =
        Panel != nullptr ? ImGui::FindWindowByName(LUIDockTreesLibrary::GetWindowName(Panel->Desc).GetCStr()) : nullptr;
    if (Window == nullptr || Window->DockNode == nullptr || Window->DockNode->VisibleWindow == nullptr
        || Window->DockNode->VisibleWindow == Window)
    {
        return {};
    }
    for (const FUIPanel& Other : Panels.GetPanels())
    {
        if (Other.bOpen && LUIDockTreesLibrary::GetWindowName(Other.Desc) == FStringView(Window->DockNode->VisibleWindow->Name))
        {
            return Other.Desc.Id;
        }
    }
    return {};
}

void MUIContext::MovePanel(FName Id, EUIDock Dock)
{
    PendingMoves.Add(Panels.KeepId(Id), Dock);
}

void MUIContext::DrawPanels()
{
    const ImGuiID DockSpaceId = GetDockSpaceId();
    BuildPendingLayout(DockSpaceId);
    PlacePanels(DockSpaceId);
    ImGui::PushStyleColor(ImGuiCol_Border, ImGui::GetStyleColorVec4(ImGuiCol_Separator));
    ImGui::DockSpaceOverViewport(DockSpaceId, ImGui::GetMainViewport(), ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::PopStyleColor();
    UpdateMiddle();

    // By index: a panel's drawing may register more panels
    const TArray<FUIPanel>& List = Panels.GetPanels();
    for (int32 Index = 0; Index < List.Num(); ++Index)
    {
        // Of the documents' area only the front panel draws, as the row above it shows the others
        const FUIPanelDesc& Desc = List[Index].Desc;
        if (!List[Index].bOpen || IsSteppedAside(Desc))
        {
            continue;
        }

        // Creating may register or remove panels, which moves the list: find the panel again by its id
        const FName Id = List[Index].Desc.Id;
        Panels.CreateOnce(Id);
        if (const FUIPanel* const Panel = Panels.FindPanel(Id); Panel != nullptr)
        {
            DrawPanel(*Panel);
        }
    }
    DrawDockButtons();
    UpdateLayoutModified();
}

void MUIContext::BuildPendingLayout(uint32 DockSpaceId)
{
    // Changes to the dock tree go before the dock space is drawn in this frame
    if (!bDockTreeBuilt && !PendingLayout.IsSet())
    {
        TResult<FUILayout> Default = LUILayoutsLibrary::FindLayout(DefaultLayoutName, GetSavedLayoutDirectory());
        PendingLayout = Default.IsOk() ? Default.StealValue() : FUILayout();

        // Panels the user opened and closed last time win over the layout's lists
        if (Panels.HasSavedState() || !Default.IsOk())
        {
            PendingLayout->Panels = Panels.SaveState();
        }
        CurrentLayout.Name = Default.IsOk() ? DefaultLayoutName : FString("Default");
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
    ENGINE_TRACE_SCOPE_TEXT(Panel.Desc.Id.GetText());
    const FUIPanelDesc& Desc = Panel.Desc;
    const FName Id = Desc.Id;
    const FString Name = LUIDockTreesLibrary::GetWindowName(Desc);
    const ImGuiID WindowId = ImHashStr(Name.GetCStr());
    const bool bFloats = WUIWindowBarWidget::IsFloating(ImGui::FindWindowByID(WindowId)) && !PendingFloating.Contains(Desc.Id);
    const bool bFocus = PanelsToFocus.Contains(Desc.Id);
    if (!bFloats)
    {
        WindowStates.Remove(WindowId);
    }
    else if (bFocus)
    {
        WUIWindowBarWidget::Unroll(*this, WindowId);
    }
    ImGui::SetNextWindowSize(ImVec2(Desc.DefaultSize.X * GetScale(), Desc.DefaultSize.Y * GetScale()), ImGuiCond_FirstUseEver);
    const ImGuiWindowFlags Placed = WUIWindowBarWidget::PlaceNext(*this, WindowId);
    PlaceFloatingPanel(Desc);
    if (bFocus)
    {
        ImGui::SetNextWindowFocus();
    }
    else
    {
        NoteFrontTab(Desc);
    }

    // Docking places windows through in-memory settings; tabs are only titles, and the documents' row names the middle ones
    const ImGuiWindow* const Last = ImGui::FindWindowByID(WindowId);
    const bool bInMiddle = Last != nullptr && Last->DockNode != nullptr && Last->DockNode->IsCentralNode();
    ImGuiWindowClass Class;
    Class.DockNodeFlagsOverrideSet = ImGuiDockNodeFlags_NoWindowMenuButton | ImGuiDockNodeFlags_NoCloseButton
        | (bInMiddle ? static_cast<ImGuiDockNodeFlags>(ImGuiDockNodeFlags_NoTabBar) : ImGuiDockNodeFlags_None);
    ImGui::SetNextWindowClass(&Class);
    const bool bBehind = !bFocus && PanelsBehind.Contains(Desc.Id);
    const ImGuiWindowFlags Flags = Placed | (Desc.bPassesKeys ? ImGuiWindowFlags_NoNavInputs : ImGuiWindowFlags_None)
        | (bBehind ? ImGuiWindowFlags_NoFocusOnAppearing : ImGuiWindowFlags_None);
    if (Desc.bEdgeToEdge)
    {
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, ImVec2(0.0f, ImGui::GetStyle().WindowPadding.y));
    }

    // A tab behind another one is muted; ImGui takes the color of its name here
    const FUIColors& Colors = GetStyle().Colors;
    const bool bFrontTab = Last == nullptr || !Last->DockIsActive || Last->DockTabIsVisible;
    ImGui::PushStyleColor(ImGuiCol_Text, LUIImGuiLibrary::ToVec4(bFrontTab ? Colors.Text : Colors.TextMuted));
    bool bOpen = true;
    const bool bVisible = ImGui::Begin(Name.GetCStr(), Desc.bDocument && !bFloats ? &bOpen : nullptr, Flags);
    ImGui::PopStyleColor();
    if (Desc.bEdgeToEdge)
    {
        ImGui::PopStyleVar();
    }

    // A new window takes focus before docking moves it, so ask again after its first frame
    if (bFocus && !ImGui::IsWindowAppearing())
    {
        PanelsToFocus.Remove(Desc.Id);
    }
    if (bBehind)
    {
        StayBehind(Desc);
    }
    DrawTabMenu(Panel);
    if (bFloats && WUIWindowBarWidget::IsFloating(ImGui::GetCurrentWindow()) && WUIWindowBarWidget::Draw(*this, Desc.bCanClose))
    {
        bOpen = false;
    }
    if (bVisible && Desc.Draw)
    {
        // A copy: registering a panel while drawing may move the registry's list, and Desc with it
        const TFunction<void()> Draw = Desc.Draw;
        const bool bRecording = Recorder.IsRecording();
        if (bRecording)
        {
            const ImVec2 Position = ImGui::GetWindowPos();
            const ImVec2 Size = ImGui::GetWindowSize();
            Recorder.BeginContainer("Window", Desc.Title, "Panel, Line, WindowPadding", Desc.Site, LUIImGuiLibrary::FromVec2(Position),
                FVector2(Position.x + Size.x, Position.y + Size.y));
        }
        ImGui::PushItemWidth(LUIImGuiLibrary::FillWidth);
        Draw();
        ImGui::PopItemWidth();
        if (bRecording)
        {
            Recorder.EndContainer();
        }
    }
    ImGui::End();
    if (!bOpen)
    {
        Panels.SetOpen(Id, false);
    }
}

void MUIContext::DrawDockButtons()
{
    for (const ImGuiStoragePair& Pair : ImGuiState->DockContext.Nodes.Data)
    {
        ImGuiDockNode* const Root = static_cast<ImGuiDockNode*>(Pair.val_p);
        const bool bFloats = Root != nullptr && Root->IsRootNode() && Root->IsFloatingNode() && Root->IsVisible;
        if (!bFloats || Root->HostWindow == nullptr || !Root->HostWindow->Active || !WUIWindowBarWidget::DrawDock(*this, *Root))
        {
            continue;
        }
        for (const FUIPanel& Panel : Panels.GetPanels())
        {
            const ImGuiWindow* const Window = ImGui::FindWindowByName(LUIDockTreesLibrary::GetWindowName(Panel.Desc).GetCStr());
            const bool bInside = Window != nullptr && Window->DockNode != nullptr && ImGui::DockNodeGetRootNode(Window->DockNode) == Root;
            if (bInside && Panel.bOpen && Panel.Desc.bCanClose)
            {
                Panels.SetOpen(Panel.Desc.Id, false);
            }
        }
    }
}

void MUIContext::PlaceFloatingPanel(const FUIPanelDesc& Desc)
{
    // Setting the position takes a docked window out of its dock
    const FUILayoutFloating* const Floating = PendingFloating.Find(Desc.Id);
    if (Floating == nullptr)
    {
        return;
    }
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    const ImVec2 Size(LMathLibrary::Min(Floating->Size.X * GetScale(), Viewport->WorkSize.x), LMathLibrary::Min(Floating->Size.Y * GetScale(), Viewport->WorkSize.y));
    const ImVec2 Position(
        LMathLibrary::Clamp(Viewport->Pos.x + Floating->Position.X * GetScale(), Viewport->WorkPos.x, Viewport->WorkPos.x + Viewport->WorkSize.x - Size.x),
        LMathLibrary::Clamp(Viewport->Pos.y + Floating->Position.Y * GetScale(), Viewport->WorkPos.y, Viewport->WorkPos.y + Viewport->WorkSize.y - Size.y));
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
        Panels.SetOpen(Panel->Desc.Id, true);
        PanelsToFocus.Add(Panel->Desc.Id);
        if (Dock == EUIDock::Floating)
        {
            const FVector2 Size = Panel->Desc.DefaultSize;
            PendingFloating.Add(Panel->Desc.Id, FUILayoutFloating(FString(Panel->Desc.Id.GetText()), GetFloatPosition(Panel->Desc, Size), Size));
        }
        else
        {
            PendingFloating.Remove(Panel->Desc.Id);
            const uint32 Node = LUIDockTreesLibrary::EnsureNode(Docks, DockSpaceId, Dock, GetScale());
            ImGui::DockBuilderDockWindow(LUIDockTreesLibrary::GetWindowName(Panel->Desc).GetCStr(), Node);
        }
    }
    PendingMoves.Clear();
}

void MUIContext::PlaceNewPanels(uint32 DockSpaceId)
{
    // Panels the layout does not place go where it keeps their id; the default ones and files dock, the rest float
    for (const FUIPanel& Panel : Panels.GetPanels())
    {
        if (PlacedPanels.Contains(Panel.Desc.Id))
        {
            continue;
        }
        PlacedPanels.Add(Panel.Desc.Id);
        if (const uint32 KeptNode = TakeKeptNode(Panel.Desc); KeptNode != 0)
        {
            ImGui::DockBuilderDockWindow(LUIDockTreesLibrary::GetWindowName(Panel.Desc).GetCStr(), KeptNode);
        }
        else if (Panel.Desc.DefaultDock != EUIDock::Floating && (Panel.Desc.bOpenByDefault || Panel.Desc.bDocument))
        {
            const uint32 Node = LUIDockTreesLibrary::EnsureNode(Docks, DockSpaceId, Panel.Desc.DefaultDock, GetScale());
            ImGui::DockBuilderDockWindow(LUIDockTreesLibrary::GetWindowName(Panel.Desc).GetCStr(), Node);
        }
        else
        {
            PendingFloating.Add(Panel.Desc.Id, FUILayoutFloating(FString(Panel.Desc.Id.GetText()), GetFloatPosition(Panel.Desc, Panel.Desc.DefaultSize), Panel.Desc.DefaultSize));
        }
    }
}

void MUIContext::NoteFrontTab(const FUIPanelDesc& Desc)
{
    const FString Name = LUIDockTreesLibrary::GetWindowName(Desc);
    const ImGuiWindow* const Window = ImGui::FindWindowByName(Name.GetCStr());
    if (Window != nullptr && Window->WasActive)
    {
        return;
    }

    // A window that never showed has its dock in its settings only
    const ImGuiWindowSettings* const Kept = Window == nullptr ? ImGui::FindWindowSettingsByID(ImHashStr(Name.GetCStr())) : nullptr;
    const ImGuiID Dock = Window != nullptr ? Window->DockId : (Kept != nullptr ? Kept->DockId : 0);
    const ImGuiDockNode* const Node = Dock != 0 ? ImGui::DockBuilderGetNode(Dock) : nullptr;
    if (Node != nullptr && Node->VisibleWindow != nullptr && Node->VisibleWindow != Window)
    {
        PanelsBehind.Add(Desc.Id, Node->VisibleWindow->TabId);
    }
}

void MUIContext::StayBehind(const FUIPanelDesc& Desc)
{
    // ImGui shows a tab when it is made, one or two frames after its window was docked
    const ImGuiWindow* const Window = ImGui::GetCurrentWindow();
    ImGuiTabBar* const Tabs = Window->DockNode != nullptr ? Window->DockNode->TabBar : nullptr;
    if (Tabs != nullptr && ImGui::TabBarFindTabByID(Tabs, Window->TabId) != nullptr)
    {
        Tabs->NextSelectedTabId = *PanelsBehind.Find(Desc.Id);
        PanelsBehind.Remove(Desc.Id);
    }
}

uint32 MUIContext::TakeKeptNode(const FUIPanelDesc& Desc)
{
    for (auto& [Node, Tabs] : Docks.UnknownTabs)
    {
        const int32 Index = Tabs.IndexOfByPredicate([&Desc](const FString& Tab)
        {
            return Desc.HasId(FName::FromRuntime(Tab));
        });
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
    if (const ImGuiWindow* const Window = ImGui::FindWindowByName(LUIDockTreesLibrary::GetWindowName(Desc).GetCStr()))
    {
        return LUIImGuiLibrary::FromVec2(ImVec2(Window->Pos.x - Viewport->Pos.x, Window->Pos.y - Viewport->Pos.y)) / GetScale() + FVector2(24.0f, 24.0f);
    }
    return LUIImGuiLibrary::FromVec2(Viewport->WorkSize) / GetScale() * 0.5f - Size * 0.5f;
}

void MUIContext::DrawTabMenu(const FUIPanel& Panel)
{
    // Right after Begin, the last item is the panel's tab or title bar
    const ImGuiDockNode* const DockNode = ImGui::GetWindowDockNode();
    // The menu's window takes the border while it begins
    ImGui::PushStyleColor(ImGuiCol_Border, LUIImGuiLibrary::ToVec4(Style.Colors.PopupLine));
    const bool bMenuOpen = ImGui::BeginPopupContextItem("##TabMenu");
    ImGui::PopStyleColor();
    if (!bMenuOpen)
    {
        return;
    }
    const FName Id = Panel.Desc.Id;
    const TOptional<EUIDock> Dock = GetPanelDock(Panel.Desc);
    const bool bHasOtherTabs = DockNode != nullptr && DockNode->Windows.Size > 1;
    const auto IsAt = [&Dock](EUIDock Place)
    {
        return Dock.IsSet() && Dock.GetValue() == Place;
    };

    {
        const MUIFontScope Scope(EUIFont::Small);
        LUILibrary::Text(Panel.Desc.Title, EUITone::Faint);
    }
    // A document out in a window of its own goes back to the documents' row
    if (Panel.Desc.bDocument && IsAt(EUIDock::Floating) && LUILibrary::MenuItem("Dock"))
    {
        MovePanel(Id, EUIDock::Center);
        FocusPanel(Id);
    }
    if (LUILibrary::MenuItem("Close", "", false, Panel.Desc.bCanClose))
    {
        Panels.SetOpen(Id, false);
    }
    if (LUILibrary::MenuItem("Close Other Tabs", "", false, bHasOtherTabs))
    {
        CloseOtherTabs(Id, DockNode->ID);
    }
    LUILibrary::Separator();
    if (LUILibrary::MenuItem("Move to Left", "", false, !IsAt(EUIDock::Left)))
    {
        MovePanel(Id, EUIDock::Left);
    }
    if (LUILibrary::MenuItem("Move to Right", "", false, !IsAt(EUIDock::Right) && !IsAt(EUIDock::RightBottom)))
    {
        MovePanel(Id, EUIDock::RightBottom);
    }
    if (LUILibrary::MenuItem("Move to Bottom", "", false, !IsAt(EUIDock::Bottom)))
    {
        MovePanel(Id, EUIDock::Bottom);
    }
    if (LUILibrary::MenuItem("Float Panel", "", false, !IsAt(EUIDock::Floating)))
    {
        MovePanel(Id, EUIDock::Floating);
    }
    LUILibrary::Separator();
    if (LUILibrary::MenuItem("Reset to Default Place", "", false, !IsAt(Panel.Desc.DefaultDock)))
    {
        MovePanel(Id, Panel.Desc.DefaultDock);
    }
    if (Panel.Desc.TabMenu)
    {
        // A copy: the menu's items may register panels, which may move the panel
        const TFunction<void()> TabMenu = Panel.Desc.TabMenu;
        TabMenu();
    }
    ImGui::EndPopup();
}

void MUIContext::CloseOtherTabs(FName Id, uint32 DockId)
{
    for (const FUIPanel& Other : Panels.GetPanels())
    {
        const ImGuiWindow* const Window = ImGui::FindWindowByName(LUIDockTreesLibrary::GetWindowName(Other.Desc).GetCStr());
        if (Other.Desc.Id != Id && Other.bOpen && Other.Desc.bCanClose && Window != nullptr && Window->DockId == DockId)
        {
            Panels.SetOpen(Other.Desc.Id, false);
        }
    }
}

TOptional<EUIDock> MUIContext::GetPanelDock(const FUIPanelDesc& Desc) const
{
    const ImGuiWindow* const Window = ImGui::FindWindowByName(LUIDockTreesLibrary::GetWindowName(Desc).GetCStr());
    if (Window == nullptr)
    {
        return {};
    }
    if (Window->DockNode == nullptr && Window->DockId == 0)
    {
        return EUIDock::Floating;
    }
    for (int32 Slot = 0; Slot < Docks.Nodes.Num(); ++Slot)
    {
        if (Docks.Nodes[Slot] != 0 && Docks.Nodes[Slot] == Window->DockId)
        {
            return static_cast<EUIDock>(Slot);
        }
    }
    return {};
}

bool MUIContext::IsPanelShown(FName Id) const
{
    const FUIPanel* const Panel = FindPanel(Id);
    if (Panel == nullptr || !Panel->bOpen || IsSteppedAside(Panel->Desc))
    {
        return false;
    }
    const ImGuiWindow* const Window = ImGui::FindWindowByName(LUIDockTreesLibrary::GetWindowName(Panel->Desc).GetCStr());

    // A window is only active once it drew in this frame, so before that the last frame counts
    return Window != nullptr && (Window->DockIsActive ? Window->DockTabIsVisible : (Window->Active || Window->WasActive) && !Window->Collapsed);
}

bool MUIContext::FindPanelArea(FName Id, FVector2& OutPosition, FVector2& OutSize) const
{
    if (!IsPanelShown(Id))
    {
        return false;
    }
    const ImGuiWindow* const Window = ImGui::FindWindowByName(LUIDockTreesLibrary::GetWindowName(FindPanel(Id)->Desc).GetCStr());
    const ImVec2 Scale = ImGui::GetIO().DisplayFramebufferScale;
    OutPosition = FVector2(Window->Pos.x * Scale.x, Window->Pos.y * Scale.y);
    OutSize = FVector2(Window->Size.x * Scale.x, Window->Size.y * Scale.y);
    return true;
}

uint32 MUIContext::GetDockSpaceId()
{
    return ImHashStr("MoonDockSpace");
}

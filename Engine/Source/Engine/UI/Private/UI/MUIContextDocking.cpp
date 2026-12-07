#include "UI/MUIContext.h"

#include "UI/Library/FUIImGui.h"
#include "UI/Library/FUILayouts.h"
#include "UI/Widgets/SUI.h"

#include <imgui_internal.h>

void MUIContext::BuildLayout(const FUILayout& Layout, uint32 DockSpaceId)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::DockBuilderRemoveNode(DockSpaceId);
    ImGui::DockBuilderAddNode(DockSpaceId, static_cast<ImGuiDockNodeFlags>(ImGuiDockNodeFlags_DockSpace) | ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::DockBuilderSetNodePos(DockSpaceId, Viewport->WorkPos);
    ImGui::DockBuilderSetNodeSize(DockSpaceId, Viewport->WorkSize);

    DockNodes.Fill(0);
    UnknownTabs.Clear();
    UnknownFloating.Clear();
    PlacedPanels.Clear();
    PendingFloating.Clear();
    PendingMoves.Clear();

    // The panels that the layout names open; the panels it does not name open as their description wants
    Panels.ResetState();
    TArray<FString> ActiveTabs;
    if (!Layout.Nodes.IsEmpty())
    {
        if (IsLayoutNodeUsed(Layout, Layout.Nodes[0].Id))
        {
            BuildLayoutNode(Layout, Layout.Nodes[0].Id, DockSpaceId, ActiveTabs);
        }
        else
        {
            KeepLayoutTabs(Layout, Layout.Nodes[0].Id, DockSpaceId);
        }
    }
    for (const FUILayoutFloating& Floating : Layout.Floating)
    {
        const FUIPanel* const FloatingPanel = FindPanel(Floating.Panel);
        if (FloatingPanel == nullptr)
        {
            UnknownFloating.Add(Floating);
            continue;
        }
        Panels.SetOpen(FloatingPanel->Desc.Id, true);
        PendingFloating.Add(FloatingPanel->Desc.Id, Floating);
        PlacedPanels.Add(FloatingPanel->Desc.Id);
    }

    // A layout that lists which panels are open has the last word, except over panels asked to come to the front
    Panels.LoadState(Layout.Panels);
    for (const FString& Id : PanelsToFocus)
    {
        Panels.SetOpen(Id, true);
    }
    for (const FString& Tab : ActiveTabs)
    {
        if (Panels.IsOpen(Tab))
        {
            PanelsToFocus.Add(Tab);
        }
    }
    ImGui::DockBuilderFinish(DockSpaceId);
}

void MUIContext::BuildLayoutNode(const FUILayout& Layout, int32 NodeId, uint32 DockNode, TArray<FString>& ActiveTabs)
{
    const FUILayoutNode* const Node = FUILayouts::FindNode(Layout, NodeId);
    if (Node == nullptr)
    {
        return;
    }
    if (Node->bSplit)
    {
        BuildLayoutSplit(Layout, *Node, DockNode, ActiveTabs);
    }
    else
    {
        BuildLayoutLeaf(*Node, DockNode, ActiveTabs);
    }
}

void MUIContext::BuildLayoutSplit(const FUILayout& Layout, const FUILayoutNode& Node, uint32 DockNode, TArray<FString>& ActiveTabs)
{
    const bool bFirstUsed = IsLayoutNodeUsed(Layout, Node.Children[0]);
    const bool bSecondUsed = IsLayoutNodeUsed(Layout, Node.Children[1]);
    if (!bFirstUsed || !bSecondUsed)
    {
        // Only one side has something to show, so it takes the whole space
        BuildLayoutNode(Layout, bFirstUsed ? Node.Children[0] : Node.Children[1], DockNode, ActiveTabs);
        KeepLayoutTabs(Layout, bFirstUsed ? Node.Children[1] : Node.Children[0], DockNode);
        return;
    }

    // Splitting hands the central area to the side opposite the split direction, so split
    // toward the side that does not hold it
    const bool bCentralFirst = FUILayouts::ContainsCentral(Layout, Node.Children[0]);
    const float Ratio = GetSplitRatio(Layout, Node, DockNode);
    ImGuiID First = 0;
    ImGuiID Second = 0;
    if (bCentralFirst)
    {
        Second = ImGui::DockBuilderSplitNode(DockNode, Node.Axis == 'X' ? ImGuiDir_Right : ImGuiDir_Down, 1.0f - Ratio, nullptr, &First);
    }
    else
    {
        First = ImGui::DockBuilderSplitNode(DockNode, Node.Axis == 'X' ? ImGuiDir_Left : ImGuiDir_Up, Ratio, nullptr, &Second);
    }
    BuildLayoutNode(Layout, Node.Children[0], First, ActiveTabs);
    BuildLayoutNode(Layout, Node.Children[1], Second, ActiveTabs);
}

float MUIContext::GetSplitRatio(const FUILayout& Layout, const FUILayoutNode& Node, uint32 DockNode) const
{
    // A side next to the central area is never thinner than a readable minimum, up to half the space
    const bool bCentralFirst = FUILayouts::ContainsCentral(Layout, Node.Children[0]);
    const bool bCentralSecond = FUILayouts::ContainsCentral(Layout, Node.Children[1]);
    const int32 Axis = Node.Axis == 'X' ? 0 : 1;
    const ImGuiDockNode* const Parent = ImGui::DockBuilderGetNode(DockNode);
    const float Extent = Parent != nullptr ? Parent->Size[Axis] : 0.0f;
    const float Ratio = FMath::Clamp(Node.Ratio, 0.05f, 0.95f);
    if (Extent <= 0.0f || bCentralFirst == bCentralSecond)
    {
        return Ratio;
    }
    const float MinShare = FMath::Min((Axis == 0 ? MinSideWidth : MinSideHeight) * GetScale() / Extent, 0.5f);
    return bCentralFirst ? FMath::Min(Ratio, 1.0f - MinShare) : FMath::Max(Ratio, MinShare);
}

void MUIContext::BuildLayoutLeaf(const FUILayoutNode& Node, uint32 DockNode, TArray<FString>& ActiveTabs)
{
    for (const EUIDock Dock : Node.Docks)
    {
        DockNodes[static_cast<int32>(Dock)] = DockNode;
    }
    for (const FString& Tab : Node.Tabs)
    {
        const FUIPanel* const Panel = FindPanel(Tab);
        if (Panel == nullptr)
        {
            UnknownTabs.FindOrAdd(DockNode).AddUnique(Tab);
            continue;
        }
        ImGui::DockBuilderDockWindow(GetWindowName(Panel->Desc).GetCStr(), DockNode);
        Panels.SetOpen(Panel->Desc.Id, true);
        PlacedPanels.Add(Panel->Desc.Id);
    }
    if (const FUIPanel* const Active = Node.Active.IsEmpty() ? nullptr : FindPanel(Node.Active))
    {
        ActiveTabs.Add(Active->Desc.Id);
    }
}

void MUIContext::KeepLayoutTabs(const FUILayout& Layout, int32 NodeId, uint32 DockNode)
{
    const FUILayoutNode* const Node = FUILayouts::FindNode(Layout, NodeId);
    if (Node == nullptr)
    {
        return;
    }
    if (Node->bSplit)
    {
        KeepLayoutTabs(Layout, Node->Children[0], DockNode);
        KeepLayoutTabs(Layout, Node->Children[1], DockNode);
        return;
    }
    for (const FString& Tab : Node->Tabs)
    {
        UnknownTabs.FindOrAdd(DockNode).AddUnique(Tab);
    }
}

bool MUIContext::IsLayoutNodeUsed(const FUILayout& Layout, int32 NodeId) const
{
    const FUILayoutNode* const Node = FUILayouts::FindNode(Layout, NodeId);
    if (Node == nullptr)
    {
        return false;
    }
    if (Node->bSplit)
    {
        return IsLayoutNodeUsed(Layout, Node->Children[0]) || IsLayoutNodeUsed(Layout, Node->Children[1]);
    }
    if (Node->bCentral)
    {
        return true;
    }
    return Panels.GetPanels().ContainsByPredicate([Node](const FUIPanel& Panel)
    {
        return Node->Tabs.Contains(Panel.Desc.Id) || Node->Docks.Contains(Panel.Desc.DefaultDock);
    });
}

uint32 MUIContext::EnsureDockNode(uint32 DockSpaceId, EUIDock Dock)
{
    const int32 Slot = static_cast<int32>(Dock);
    if (DockNodes[Slot] != 0 && ImGui::DockBuilderGetNode(DockNodes[Slot]) != nullptr)
    {
        return DockNodes[Slot];
    }

    // Right, upper right and lower right share one side until the layout splits it
    if (Dock == EUIDock::RightTop || Dock == EUIDock::RightBottom || Dock == EUIDock::Right)
    {
        for (const EUIDock Side : {EUIDock::RightBottom, EUIDock::Right, EUIDock::RightTop})
        {
            const uint32 Node = DockNodes[static_cast<int32>(Side)];
            if (Node != 0 && ImGui::DockBuilderGetNode(Node) != nullptr)
            {
                DockNodes[Slot] = Node;
                return Node;
            }
        }
    }

    ImGuiDockNode* const Central = ImGui::DockBuilderGetCentralNode(DockSpaceId);
    if (Central == nullptr)
    {
        return DockSpaceId;
    }
    if (Dock == EUIDock::Center)
    {
        DockNodes[Slot] = Central->ID;
        return Central->ID;
    }

    // Each new side takes a readable width from the central area, but never more than half of it
    const float Width = FMath::Max(Central->Size.x, 1.0f);
    const float Height = FMath::Max(Central->Size.y, 1.0f);
    ImGuiDir Direction = ImGuiDir_Right;
    float Share = FMath::Clamp(MinSideWidth * GetScale() / Width, 0.2f, 0.5f);
    if (Dock == EUIDock::Left)
    {
        Direction = ImGuiDir_Left;
    }
    else if (Dock == EUIDock::Bottom)
    {
        Direction = ImGuiDir_Down;
        Share = FMath::Clamp(MinSideHeight * GetScale() / Height, 0.2f, 0.5f);
    }
    ImGuiID Remaining = 0;
    const ImGuiID Node = ImGui::DockBuilderSplitNode(Central->ID, Direction, Share, nullptr, &Remaining);
    DockNodes[Slot] = Node;
    ImGui::DockBuilderFinish(DockSpaceId);
    return Node;
}

FUILayout MUIContext::CaptureLayout() const
{
    const ImGuiDockNode* const Root = ImGui::GetCurrentContext() != nullptr ? ImGui::DockBuilderGetNode(GetDockSpaceId()) : nullptr;
    if (!bDockTreeBuilt || Root == nullptr)
    {
        FUILayout Known = CurrentLayout;
        Known.Panels = Panels.SaveState();
        return Known;
    }

    FUILayout Layout;
    Layout.Name = CurrentLayout.Name;
    Layout.bModified = CurrentLayout.bModified;
    TMap<uint32, int32> Leaves;
    (void)CaptureLayoutNode(Root->ID, Layout, Leaves);

    // Windows rather than registered panels, so panels that unregister before the last save keep their place
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    Layout.Panels = Panels.SaveState();
    for (const ImGuiWindow* const Window : ImGui::GetCurrentContext()->Windows)
    {
        const FStringView Id = GetPanelId(Window->Name);
        if (Id.IsEmpty())
        {
            continue;
        }

        // A closed panel keeps its place in the tree, so it opens there again
        if (!Layout.Panels.Open.Contains(FString(Id)))
        {
            if (const int32* const Leaf = Leaves.Find(Window->DockId))
            {
                Layout.Nodes[*Leaf].Tabs.AddUnique(FString(Id));
            }
            continue;
        }
        if (Window->DockNode == nullptr && Window->DockId == 0 && (Window->Flags & ImGuiWindowFlags_ChildWindow) == 0)
        {
            Layout.Floating.Add({FString(Id),
                {(Window->Pos.x - Viewport->Pos.x) / GetScale(), (Window->Pos.y - Viewport->Pos.y) / GetScale()},
                {Window->Size.x / GetScale(), Window->Size.y / GetScale()}});
        }
    }
    for (const FUILayoutFloating& Floating : UnknownFloating)
    {
        Layout.Floating.Add(Floating);
    }
    return Layout;
}

int32 MUIContext::CaptureLayoutNode(uint32 NodeId, FUILayout& Layout, TMap<uint32, int32>& Leaves) const
{
    const ImGuiDockNode& Node = *ImGui::DockBuilderGetNode(NodeId);
    // Ids follow the order the nodes are visited, root first, so the file stays stable
    const int32 Index = Layout.Nodes.Num();
    const int32 Id = Index + 1;
    Layout.Nodes.Add(FUILayoutNode{.Id = Id});

    if (Node.IsSplitNode())
    {
        // A hidden side keeps the size it was given last, which is the one to restore
        const int32 Axis = Node.SplitAxis == ImGuiAxis_X ? 0 : 1;
        const ImGuiDockNode& FirstNode = *Node.ChildNodes[0];
        const ImGuiDockNode& SecondNode = *Node.ChildNodes[1];
        const bool bBothVisible = FirstNode.IsVisible && SecondNode.IsVisible;
        const float FirstSize = bBothVisible ? FirstNode.Size[Axis] : FirstNode.SizeRef[Axis];
        const float SecondSize = bBothVisible ? SecondNode.Size[Axis] : SecondNode.SizeRef[Axis];
        const int32 First = CaptureLayoutNode(FirstNode.ID, Layout, Leaves);
        const int32 Second = CaptureLayoutNode(SecondNode.ID, Layout, Leaves);
        FUILayoutNode& Split = Layout.Nodes[Index];
        Split.bSplit = true;
        Split.Axis = Axis == 0 ? 'X' : 'Y';
        Split.Ratio = FirstSize + SecondSize > 0.0f ? FirstSize / (FirstSize + SecondSize) : 0.5f;
        Split.Children[0] = First;
        Split.Children[1] = Second;
        return Id;
    }

    Leaves.Add(Node.ID, Index);
    CaptureLayoutLeaf(Node.ID, Layout.Nodes[Index]);
    return Id;
}

void MUIContext::CaptureLayoutLeaf(uint32 NodeId, FUILayoutNode& Leaf) const
{
    const ImGuiDockNode& Node = *ImGui::DockBuilderGetNode(NodeId);
    Leaf.bCentral = Node.IsCentralNode();
    if (Node.TabBar != nullptr)
    {
        for (const ImGuiTabItem& Tab : Node.TabBar->Tabs)
        {
            if (Tab.Window != nullptr && !GetPanelId(Tab.Window->Name).IsEmpty())
            {
                Leaf.Tabs.Add(FString(GetPanelId(Tab.Window->Name)));
            }
        }
    }
    for (const ImGuiWindow* const Window : Node.Windows)
    {
        if (!GetPanelId(Window->Name).IsEmpty())
        {
            Leaf.Tabs.AddUnique(FString(GetPanelId(Window->Name)));
        }
    }
    if (Node.VisibleWindow != nullptr && Leaf.Tabs.Num() > 1)
    {
        Leaf.Active = FString(GetPanelId(Node.VisibleWindow->Name));
    }
    if (const TArray<FString>* const Unknown = UnknownTabs.Find(Node.ID))
    {
        for (const FString& Tab : *Unknown)
        {
            Leaf.Tabs.AddUnique(Tab);
        }
    }
    for (int32 Slot = 0; Slot < DockNodes.Num(); ++Slot)
    {
        if (DockNodes[Slot] == Node.ID)
        {
            Leaf.Docks.Add(static_cast<EUIDock>(Slot));
        }
    }
}

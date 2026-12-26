#include "UI/Libraries/LUIDockTreesLibrary.h"

#include "UI/Libraries/LUILayoutsLibrary.h"
#include "UI/Registries/MUIPanelRegistry.h"
#include "UI/Types/FUIPanelDesc.h"

#include <imgui_internal.h>

// The narrowest a column beside the central area gets when a layout is built, in design pixels
static constexpr float MinSideWidth = 280.0f;

// The lowest a row above or below the central area gets when a layout is built, in design pixels
static constexpr float MinSideHeight = 160.0f;

// What the window id of an open file's tab starts with
static constexpr FStringView DocumentMark = "File:";

void LUIDockTreesLibrary::Build(const FUILayout& Layout, uint32 DockSpaceId, const MUIPanelRegistry& Panels, float Scale,
    FUIDockTree& Tree, TArray<FName>& Docked, TArray<FName>& ActiveTabs)
{
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
    ImGui::DockBuilderRemoveNode(DockSpaceId);
    ImGui::DockBuilderAddNode(DockSpaceId, static_cast<ImGuiDockNodeFlags>(ImGuiDockNodeFlags_DockSpace) | ImGuiDockNodeFlags_PassthruCentralNode);
    ImGui::DockBuilderSetNodePos(DockSpaceId, Viewport->WorkPos);
    ImGui::DockBuilderSetNodeSize(DockSpaceId, Viewport->WorkSize);
    Tree.Nodes.Fill(0);
    Tree.UnknownTabs.Clear();

    LBuildLibrary Build(Layout, Panels, Scale, Tree, Docked, ActiveTabs);
    if (!Layout.Nodes.IsEmpty())
    {
        if (IsNodeUsed(Build, Layout.Nodes[0].Id))
        {
            BuildNode(Build, Layout.Nodes[0].Id, DockSpaceId);
        }
        else
        {
            KeepTabs(Build, Layout.Nodes[0].Id, DockSpaceId);
        }
    }
    ImGui::DockBuilderFinish(DockSpaceId);
}

void LUIDockTreesLibrary::BuildNode(LBuildLibrary& Build, int32 NodeId, uint32 DockNode)
{
    const FUILayoutNode* const Node = LUILayoutsLibrary::FindNode(Build.Layout, NodeId);
    if (Node == nullptr)
    {
        return;
    }
    if (Node->bSplit)
    {
        BuildSplit(Build, *Node, DockNode);
    }
    else
    {
        BuildLeaf(Build, *Node, DockNode);
    }
}

void LUIDockTreesLibrary::BuildSplit(LBuildLibrary& Build, const FUILayoutNode& Node, uint32 DockNode)
{
    const bool bFirstUsed = IsNodeUsed(Build, Node.Children[0]);
    const bool bSecondUsed = IsNodeUsed(Build, Node.Children[1]);
    if (!bFirstUsed || !bSecondUsed)
    {
        // Only one side has something to show, so it takes the whole space
        BuildNode(Build, bFirstUsed ? Node.Children[0] : Node.Children[1], DockNode);
        KeepTabs(Build, bFirstUsed ? Node.Children[1] : Node.Children[0], DockNode);
        return;
    }

    // A split gives the central area to the opposite side
    const bool bCentralFirst = LUILayoutsLibrary::ContainsCentral(Build.Layout, Node.Children[0]);
    const float Ratio = GetSplitRatio(Build, Node, DockNode);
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
    BuildNode(Build, Node.Children[0], First);
    BuildNode(Build, Node.Children[1], Second);
}

float LUIDockTreesLibrary::GetSplitRatio(const LBuildLibrary& Build, const FUILayoutNode& Node, uint32 DockNode)
{
    // A side next to the central area is never thinner than a readable minimum, up to half the space
    const bool bCentralFirst = LUILayoutsLibrary::ContainsCentral(Build.Layout, Node.Children[0]);
    const bool bCentralSecond = LUILayoutsLibrary::ContainsCentral(Build.Layout, Node.Children[1]);
    const int32 Axis = Node.Axis == 'X' ? 0 : 1;
    const ImGuiDockNode* const Parent = ImGui::DockBuilderGetNode(DockNode);
    const float Extent = Parent != nullptr ? Parent->Size[Axis] : 0.0f;
    const float Ratio = LMathLibrary::Clamp(Node.Ratio, 0.05f, 0.95f);
    if (Extent <= 0.0f || bCentralFirst == bCentralSecond)
    {
        return Ratio;
    }
    const float MinShare = LMathLibrary::Min((Axis == 0 ? MinSideWidth : MinSideHeight) * Build.Scale / Extent, 0.5f);
    return bCentralFirst ? LMathLibrary::Min(Ratio, 1.0f - MinShare) : LMathLibrary::Max(Ratio, MinShare);
}

void LUIDockTreesLibrary::BuildLeaf(LBuildLibrary& Build, const FUILayoutNode& Node, uint32 DockNode)
{
    for (const EUIDock Dock : Node.Docks)
    {
        Build.Tree.Nodes[static_cast<int32>(Dock)] = DockNode;
    }
    for (const FString& Tab : Node.Tabs)
    {
        const FUIPanel* const Panel = Build.Panels.FindPanel(FName::FromRuntime(Tab));
        if (Panel == nullptr)
        {
            Build.Tree.UnknownTabs.FindOrAdd(DockNode).AddUnique(Tab);
            continue;
        }
        ImGui::DockBuilderDockWindow(GetWindowName(Panel->Desc).GetCStr(), DockNode);
        Build.Docked.Add(Panel->Desc.Id);
    }
    if (const FUIPanel* const Active = Node.Active.IsEmpty() ? nullptr : Build.Panels.FindPanel(FName::FromRuntime(Node.Active)))
    {
        Build.ActiveTabs.Add(Active->Desc.Id);
    }
}

void LUIDockTreesLibrary::KeepTabs(LBuildLibrary& Build, int32 NodeId, uint32 DockNode)
{
    const FUILayoutNode* const Node = LUILayoutsLibrary::FindNode(Build.Layout, NodeId);
    if (Node == nullptr)
    {
        return;
    }
    if (Node->bSplit)
    {
        KeepTabs(Build, Node->Children[0], DockNode);
        KeepTabs(Build, Node->Children[1], DockNode);
        return;
    }
    for (const FString& Tab : Node->Tabs)
    {
        Build.Tree.UnknownTabs.FindOrAdd(DockNode).AddUnique(Tab);
    }
}

bool LUIDockTreesLibrary::IsNodeUsed(const LBuildLibrary& Build, int32 NodeId)
{
    const FUILayoutNode* const Node = LUILayoutsLibrary::FindNode(Build.Layout, NodeId);
    if (Node == nullptr)
    {
        return false;
    }
    if (Node->bSplit)
    {
        return IsNodeUsed(Build, Node->Children[0]) || IsNodeUsed(Build, Node->Children[1]);
    }
    if (Node->bCentral)
    {
        return true;
    }
    return Build.Panels.GetPanels().ContainsByPredicate([Node](const FUIPanel& Panel)
    {
        return Node->Tabs.Contains(FString(Panel.Desc.Id.GetText())) || Node->Docks.Contains(Panel.Desc.DefaultDock);
    });
}

uint32 LUIDockTreesLibrary::EnsureNode(FUIDockTree& Tree, uint32 DockSpaceId, EUIDock Dock, float Scale)
{
    // A side that a layout has in its central area gets a place of its own there
    const int32 Slot = static_cast<int32>(Dock);
    const ImGuiDockNode* const Kept = Tree.Nodes[Slot] != 0 ? ImGui::DockBuilderGetNode(Tree.Nodes[Slot]) : nullptr;
    if (Kept != nullptr && (Dock == EUIDock::Center || !Kept->IsCentralNode()))
    {
        return Kept->ID;
    }

    // Right, upper right and lower right share one side until the layout splits it
    if (Dock == EUIDock::RightTop || Dock == EUIDock::RightBottom || Dock == EUIDock::Right)
    {
        for (const EUIDock Side : {EUIDock::RightBottom, EUIDock::Right, EUIDock::RightTop})
        {
            const uint32 Node = Tree.Nodes[static_cast<int32>(Side)];
            if (Node != 0 && ImGui::DockBuilderGetNode(Node) != nullptr)
            {
                Tree.Nodes[Slot] = Node;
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
        Tree.Nodes[Slot] = Central->ID;
        return Central->ID;
    }

    // Each new side takes a readable width from the central area, but never more than half of it
    const float Width = LMathLibrary::Max(Central->Size.x, 1.0f);
    const float Height = LMathLibrary::Max(Central->Size.y, 1.0f);
    ImGuiDir Direction = ImGuiDir_Right;
    float Share = LMathLibrary::Clamp(MinSideWidth * Scale / Width, 0.2f, 0.5f);
    if (Dock == EUIDock::Left)
    {
        Direction = ImGuiDir_Left;
    }
    else if (Dock == EUIDock::Bottom)
    {
        Direction = ImGuiDir_Down;
        Share = LMathLibrary::Clamp(MinSideHeight * Scale / Height, 0.2f, 0.5f);
    }
    ImGuiID Remaining = 0;
    const ImGuiID Node = ImGui::DockBuilderSplitNode(Central->ID, Direction, Share, nullptr, &Remaining);
    Tree.Nodes[Slot] = Node;
    ImGui::DockBuilderFinish(DockSpaceId);
    return Node;
}

bool LUIDockTreesLibrary::Capture(const FUIDockTree& Tree, uint32 DockSpaceId, float Scale, FUILayout& Layout)
{
    const ImGuiDockNode* const Root = ImGui::GetCurrentContext() != nullptr ? ImGui::DockBuilderGetNode(DockSpaceId) : nullptr;
    if (Root == nullptr)
    {
        return false;
    }
    TMap<uint32, int32> Leaves;
    (void)CaptureNode(Tree, Root->ID, Layout, Leaves);

    // Windows rather than registered panels, so unregistered panels keep their place
    const ImGuiViewport* const Viewport = ImGui::GetMainViewport();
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
            Layout.Floating.Add(FUILayoutFloating(FString(Id),
                FVector2((Window->Pos.x - Viewport->Pos.x) / Scale, (Window->Pos.y - Viewport->Pos.y) / Scale),
                FVector2(Window->SizeFull.x / Scale, Window->SizeFull.y / Scale)));
        }
    }
    return true;
}

int32 LUIDockTreesLibrary::CaptureNode(const FUIDockTree& Tree, uint32 NodeId, FUILayout& Layout, TMap<uint32, int32>& Leaves)
{
    const ImGuiDockNode& Node = *ImGui::DockBuilderGetNode(NodeId);
    // Ids follow the order the nodes are visited, root first, so the file stays stable
    const int32 Index = Layout.Nodes.Num();
    const int32 Id = Index + 1;
    FUILayoutNode LayoutNode;
    LayoutNode.Id = Id;
    Layout.Nodes.Add(MoveTemp(LayoutNode));

    if (Node.IsSplitNode())
    {
        // A hidden side keeps the size it was given last, which is the one to restore
        const int32 Axis = Node.SplitAxis == ImGuiAxis_X ? 0 : 1;
        const ImGuiDockNode& FirstNode = *Node.ChildNodes[0];
        const ImGuiDockNode& SecondNode = *Node.ChildNodes[1];
        const bool bBothVisible = FirstNode.IsVisible && SecondNode.IsVisible;
        const float FirstSize = bBothVisible ? FirstNode.Size[Axis] : FirstNode.SizeRef[Axis];
        const float SecondSize = bBothVisible ? SecondNode.Size[Axis] : SecondNode.SizeRef[Axis];
        const int32 First = CaptureNode(Tree, FirstNode.ID, Layout, Leaves);
        const int32 Second = CaptureNode(Tree, SecondNode.ID, Layout, Leaves);
        FUILayoutNode& Split = Layout.Nodes[Index];
        Split.bSplit = true;
        Split.Axis = Axis == 0 ? 'X' : 'Y';
        Split.Ratio = FirstSize + SecondSize > 0.0f ? FirstSize / (FirstSize + SecondSize) : 0.5f;
        Split.Children[0] = First;
        Split.Children[1] = Second;
        return Id;
    }

    Leaves.Add(Node.ID, Index);
    CaptureLeaf(Tree, Node.ID, Layout.Nodes[Index]);
    return Id;
}

void LUIDockTreesLibrary::CaptureLeaf(const FUIDockTree& Tree, uint32 NodeId, FUILayoutNode& Leaf)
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
    if (Node.VisibleWindow != nullptr && Leaf.Tabs.Num() > 1 && !GetPanelId(Node.VisibleWindow->Name).IsEmpty())
    {
        Leaf.Active = FString(GetPanelId(Node.VisibleWindow->Name));
    }
    if (const TArray<FString>* const Unknown = Tree.UnknownTabs.Find(Node.ID))
    {
        for (const FString& Tab : *Unknown)
        {
            Leaf.Tabs.AddUnique(Tab);
        }
    }
    for (int32 Slot = 0; Slot < Tree.Nodes.Num(); ++Slot)
    {
        if (Tree.Nodes[Slot] == Node.ID)
        {
            Leaf.Docks.Add(static_cast<EUIDock>(Slot));
        }
    }
}

FString LUIDockTreesLibrary::GetWindowName(const FUIPanelDesc& Desc)
{
    // The part after ### is the window's identity, so the title before it may change, as a count does
    if (Desc.bDocument)
    {
        return FString::Format("{}###{}{}", Desc.Title, DocumentMark, Desc.Id.GetText());
    }
    return FString::Format("{}###{}", Desc.GetTabTitle(), Desc.Id.GetText());
}

FStringView LUIDockTreesLibrary::GetPanelId(FStringView WindowName)
{
    // The tab of an open file is no part of a layout
    const int32 Separator = WindowName.Find("###");
    const FStringView Id = Separator == IndexNone ? FStringView() : WindowName.RightChop(Separator + 3);
    return Id.StartsWith(DocumentMark) ? FStringView() : Id;
}

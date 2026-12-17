#pragma once

#include "CoreMinimal.h"
#include "Strings/FName.h"
#include "UI/Data/FUIDockTree.h"
#include "UI/Data/FUILayout.h"

// Builds a layout into dock nodes and reads the dock nodes back into a layout. Dock nodes are named by their ids, in
// the current ImGui context
//
//     FUIDockTree Tree;
//     FUIDockTrees::Build(Layout, DockSpaceId, Panels, Scale, Tree, Docked, ActiveTabs);
//     FUILayout Now;
//     FUIDockTrees::Capture(Tree, DockSpaceId, Scale, Now);
class FUIDockTrees final
{
public: // Functions
    FUIDockTrees() = delete;

    /**
     * Rebuilds the dock space DockSpaceId over the main viewport as the tree of Layout, and docks the panels of Panels
     * that it names. Fills Tree; adds the docked panels' ids to Docked and the front tabs' ids to ActiveTabs
     */
    static void Build(const FUILayout& Layout, uint32 DockSpaceId, const class MUIPanelRegistry& Panels, float Scale,
        FUIDockTree& Tree, TArray<FName>& Docked, TArray<FName>& ActiveTabs);

    /** The dock node for Dock in Tree, made by splitting the central area of DockSpaceId when Tree has none */
    [[nodiscard]] static uint32 EnsureNode(FUIDockTree& Tree, uint32 DockSpaceId, EUIDock Dock, float Scale);

    /**
     * Adds to Layout the nodes of the dock space DockSpaceId, the places of the closed panels, and the open panels
     * that float; Layout.Panels says which panels are open. False, with Layout unchanged, when the dock space does not
     * exist
     */
    static bool Capture(const FUIDockTree& Tree, uint32 DockSpaceId, float Scale, FUILayout& Layout);

    /** The ImGui window name of a panel: its title, and its id after "###" so that renaming keeps its place */
    [[nodiscard]] static FString GetWindowName(const struct FUIPanelDesc& Desc);

    /** The panel id in an ImGui window name, or empty when the window is not a panel */
    [[nodiscard]] static FStringView GetPanelId(FStringView WindowName);

private: // Functions
    /** What a build reads and fills as it walks the layout's tree */
    struct FBuild final
    {
        /** The layout being built */
        const FUILayout& Layout;

        /** The registered panels */
        const class MUIPanelRegistry& Panels;

        /** Pixels for each design pixel */
        float Scale = 1.0f;

        /** The dock nodes made */
        FUIDockTree& Tree;

        /** The ids of the panels docked */
        TArray<FName>& Docked;

        /** The ids of the front tabs */
        TArray<FName>& ActiveTabs;

        /** Constructor */
        FBuild(const FUILayout& InLayout, const class MUIPanelRegistry& InPanels, float InScale, FUIDockTree& InTree, TArray<FName>& InDocked,
            TArray<FName>& InActiveTabs)
            : Layout(InLayout), Panels(InPanels), Scale(InScale), Tree(InTree), Docked(InDocked), ActiveTabs(InActiveTabs)
        {
        }
    };

    /** Builds the node NodeId of the layout into the dock node DockNode */
    static void BuildNode(FBuild& Build, int32 NodeId, uint32 DockNode);

    /** Splits DockNode in two as the split node Node asks, and builds both sides. A side with nothing to show gives its space to the other */
    static void BuildSplit(FBuild& Build, const FUILayoutNode& Node, uint32 DockNode);

    /** The share of DockNode that the first side of the split node Node takes, keeping a side next to the central area readable */
    [[nodiscard]] static float GetSplitRatio(const FBuild& Build, const FUILayoutNode& Node, uint32 DockNode);

    /** Docks the tabs of the leaf node Node into DockNode and records its dock positions and its front tab */
    static void BuildLeaf(FBuild& Build, const FUILayoutNode& Node, uint32 DockNode);

    /** Keeps the tab ids below the node NodeId with DockNode, for a part of the tree that is not built */
    static void KeepTabs(FBuild& Build, int32 NodeId, uint32 DockNode);

    /** True when the node NodeId holds something to show: the central area, a registered panel, or a dock that a registered panel wants */
    [[nodiscard]] static bool IsNodeUsed(const FBuild& Build, int32 NodeId);

    /** Adds the dock node NodeId and the nodes below it to Layout, and returns its id in Layout. Maps dock node ids to node indices in Leaves */
    static int32 CaptureNode(const FUIDockTree& Tree, uint32 NodeId, FUILayout& Layout, TMap<uint32, int32>& Leaves);

    /** Fills Leaf from the dock node NodeId that holds tabs: the central flag, the panels' tabs, the front tab and the dock positions */
    static void CaptureLeaf(const FUIDockTree& Tree, uint32 NodeId, FUILayoutNode& Leaf);
};

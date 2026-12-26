#pragma once

#include "Core/CoreMinimal.h"
#include "Core/Strings/Types/FName.h"
#include "UI/Types/FUIDockTree.h"
#include "UI/Types/FUILayout.h"

// Builds a layout into dock nodes and reads dock nodes back into a layout
class LUIDockTreesLibrary final
{
public: // Functions
    LUIDockTreesLibrary() = delete;

    /** Rebuilds dock space DockSpaceId as Layout's tree and docks the named Panels */
    static void Build(const FUILayout& Layout, uint32 DockSpaceId, const class MUIPanelRegistry& Panels, float Scale,
        FUIDockTree& Tree, TArray<FName>& Docked, TArray<FName>& ActiveTabs);

    /** The dock node for Dock in Tree, made by splitting when Tree has none */
    [[nodiscard]] static uint32 EnsureNode(FUIDockTree& Tree, uint32 DockSpaceId, EUIDock Dock, float Scale);

    /** Adds the dock space's nodes, closed panel places and floating panels to Layout */
    static bool Capture(const FUIDockTree& Tree, uint32 DockSpaceId, float Scale, FUILayout& Layout);

    /** The ImGui window name of a panel: its title, then its id after "###" */
    [[nodiscard]] static FString GetWindowName(const struct FUIPanelDesc& Desc);

    /** The panel id in an ImGui window name, or empty when the window is not a panel */
    [[nodiscard]] static FStringView GetPanelId(FStringView WindowName);

private: // Functions
    /** What a build reads and fills as it walks the layout's tree */
    struct LBuildLibrary final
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
        LBuildLibrary(const FUILayout& InLayout, const class MUIPanelRegistry& InPanels, float InScale, FUIDockTree& InTree, TArray<FName>& InDocked,
            TArray<FName>& InActiveTabs)
            : Layout(InLayout), Panels(InPanels), Scale(InScale), Tree(InTree), Docked(InDocked), ActiveTabs(InActiveTabs)
        {
        }
    };

    /** Builds the node NodeId of the layout into the dock node DockNode */
    static void BuildNode(LBuildLibrary& Build, int32 NodeId, uint32 DockNode);

    /** Splits DockNode as split node Node asks and builds both sides */
    static void BuildSplit(LBuildLibrary& Build, const FUILayoutNode& Node, uint32 DockNode);

    /** The share of DockNode taken by the first side of split node Node */
    [[nodiscard]] static float GetSplitRatio(const LBuildLibrary& Build, const FUILayoutNode& Node, uint32 DockNode);

    /** Docks the tabs of the leaf node Node into DockNode */
    static void BuildLeaf(LBuildLibrary& Build, const FUILayoutNode& Node, uint32 DockNode);

    /** Keeps the tab ids below the node NodeId with DockNode, for a part of the tree that is not built */
    static void KeepTabs(LBuildLibrary& Build, int32 NodeId, uint32 DockNode);

    /** True when node NodeId holds something to show */
    [[nodiscard]] static bool IsNodeUsed(const LBuildLibrary& Build, int32 NodeId);

    /** Adds dock node NodeId and its children to Layout and returns its id */
    static int32 CaptureNode(const FUIDockTree& Tree, uint32 NodeId, FUILayout& Layout, TMap<uint32, int32>& Leaves);

    /** Fills Leaf from tab-holding dock node NodeId */
    static void CaptureLeaf(const FUIDockTree& Tree, uint32 NodeId, FUILayoutNode& Leaf);
};

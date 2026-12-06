#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUIPanelState.h"
#include "UI/UITypes.h"

// One node of a layout tree: a split into two nodes, or a stack of panel tabs
struct FUILayoutNode final
{
    /** The node's number in the file. The first node is the root */
    int32 Id = 0;

    /** True for a split; false for a tab stack */
    bool bSplit = false;

    /** For a split: 'X' puts the children side by side, 'Y' puts them one above the other */
    char Axis = 'X';

    /** For a split: the first child's share of the space, from 0 to 1 */
    float Ratio = 0.5f;

    /** For a split: the ids of the first (left or top) and second (right or bottom) child */
    int32 Children[2] = {0, 0};

    /** For a tab stack: the panel ids, in tab order */
    TArray<FString> Tabs{};

    /** For a tab stack: the panel shown in front */
    FString Active{};

    /** For a tab stack: true for the central area, which shows the game or the viewport through it */
    bool bCentral = false;

    /** For a tab stack: the default docks it collects, so panels that the layout does not name land in it */
    TArray<EUIDock> Docks{};
};

// A panel that floats in a window of its own
struct FUILayoutFloating final
{
    /** The panel id */
    FString Panel;

    /** The top-left corner, in design pixels from the top-left of the main window */
    FVector2 Position;

    /** The size, in design pixels */
    FVector2 Size;
};

// Where every panel goes: a tree of splits and tab stacks, the floating panels, and which
// panels are open. Saved as TOML in a fixed order, so files are easy to read and to diff:
//
//     [Layout]                      [[Node]]
//     Name = "Debug"                Id = 2
//     Format = 1                    Tabs = ["Debug.Output", "Debug.Insights"]
//                                   Active = "Debug.Insights"
//     [[Node]]                      Docks = ["Bottom"]
//     Id = 1
//     Split = "Y"                   [[Floating]]
//     Ratio = 0.7                   Panel = "Debug.Stats"
//     Children = [3, 2]             Rect = [40, 60, 320, 240]
//
// Panel ids that no panel has at the moment are kept, so a layout survives a plugin that
// is switched off
struct FUILayout final
{
public: // Variables
    /** The version of the file format that this code writes */
    static constexpr int32 FormatVersion = 1;

    /** The layout's name, such as "Default" or a name the user gave it */
    FString Name;

    /** True when the user changed the layout after choosing it */
    bool bModified = false;

    /** The tree, root first. Empty when the layout does not place docked panels */
    TArray<FUILayoutNode> Nodes;

    /** The floating panels */
    TArray<FUILayoutFloating> Floating;

    /** Which panels are open */
    FUIPanelState Panels;
};

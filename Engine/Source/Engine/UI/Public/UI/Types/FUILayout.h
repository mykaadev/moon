#pragma once

#include "Core/CoreMinimal.h"
#include "UI/Types/FUIPanelState.h"
#include "UI/Types/UITypes.h"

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
    TArray<FString> Tabs;

    /** For a tab stack: the panel shown in front */
    FString Active;

    /** For a tab stack: true for the central area, which shows the game or the viewport through it */
    bool bCentral = false;

    /** For a tab stack: the default docks it collects */
    TArray<EUIDock> Docks;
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

// Where every panel goes; saved as ordered TOML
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

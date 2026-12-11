#pragma once

#include "CoreMinimal.h"
#include "UI/Data/FUISite.h"

// One widget drawn in a frame, as the UI inspector sees it: what it is, where it is on the
// screen, its state, the style tokens it reads, the line of code that drew it and, for a widget
// that a file lays out, the line of that file
struct FUIWidgetRecord final
{
    /** A fact about the widget beyond its box and state, such as its anchor */
    struct FFact
    {
        /** What the fact tells, such as "Anchor" */
        FStringView Name{};

        /** Its value, such as "TopLeft · 14, 6" */
        FString Value{};
    };

    /** The kind of widget, such as "Button", "DragFloat" or "Window" */
    FStringView Kind{};

    /** The identity in its panel: the label, or the id of a widget without one */
    FString Id{};

    /** The top-left corner on the screen, in pixels */
    FVector2 Min = FVector2::Zero();

    /** The bottom-right corner on the screen, in pixels */
    FVector2 Max = FVector2::Zero();

    /** The index of the widget that holds it in the frame's records, or -1 for a window */
    int32 Parent = -1;

    /** For a widget without a parent, how far in front its window is: a higher layer covers a lower one */
    int32 Layer = 0;

    /** The style tokens the widget reads, separated by commas, such as "Field, Text, FramePadding" */
    FStringView Tokens{};

    /** The line of code that drew it */
    FUISite Site{};

    /** True while the mouse is over it */
    bool bHovered = false;

    /** True while it is held down */
    bool bActive = false;

    /** True when it takes no input */
    bool bDisabled = false;

    /** True when it has the keyboard focus */
    bool bFocused = false;

    /** The file that lays it out, such as a game screen's .widget file; empty for a widget that code places */
    FString AssetFile{};

    /** The line in AssetFile */
    int32 AssetLine = 0;

    /** More facts about it, in order */
    TArray<FFact> Facts{};
};

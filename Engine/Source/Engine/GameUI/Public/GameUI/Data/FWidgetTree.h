#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "GameUI/GameUITypes.h"

// One widget of a screen, as a .widget file describes it
struct FWidgetNode final
{
    /** Its name, which the game and its children refer to */
    FString Name{};

    /** What it is */
    EWidgetKind Kind = EWidgetKind::Panel;

    /** The widget it sits in, by its place in the tree; -1 for the screen */
    int32 Parent = -1;

    /** The bound screen point it sits on, by name, such as a marker over a place in the world; empty to sit in its parent */
    FString Follow{};

    /** Where it keeps to in its parent */
    EWidgetAnchor Anchor = EWidgetAnchor::TopLeft;

    /** How far inward from its anchor it sits, in units of the screen */
    FVector2 Offset{};

    /** Its size in units of the screen; a text with no width takes its text's width */
    FVector2 Size{};

    /** The style it draws with, by name */
    FString Style{};

    /** Its text, where {Name} becomes the text bound to Name */
    FString Text{};

    /** Where its text sits across its box */
    EWidgetAlign Align = EWidgetAlign::Left;

    /** The number that fills a bar, by name */
    FString Value{};

    /** The flag that shows it, by name, or !Name to show it while the flag is off; always shown when empty */
    FString Visible{};

    /** The color that replaces its style's text or fill color, by name */
    FString Color{};

    /** The texture an image shows */
    FAssetId Image{};

    /** The line of its [[Node]] table in its file; 0 when no file placed it */
    int32 Line = 0;
};

// A screen of game UI: its widgets, parents before their children, and the styles they use
struct FWidgetTree final
{
    /** The widgets, each parent before its children */
    TArray<FWidgetNode> Nodes;

    /** The .style asset that names the widgets' styles */
    FAssetId Styles{};

    /** The screen's height in its own units; the screen is scaled to fill the picture's height */
    float Height = 720.0f;

    /** The line of its [Widget] table in its file; 0 when it has none */
    int32 Line = 0;
};

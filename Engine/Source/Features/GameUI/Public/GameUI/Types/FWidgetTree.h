#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Reflection/Types/TAnyOf.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "GameUI/Types/GameWidgets.h"
#include "GameUI/Types/GameUITypes.h"

// One widget of a screen, as a .widget file describes it
struct FWidgetNode final
{
    /** True when it can be chosen */
    [[nodiscard]] bool IsButton() const { return What.IsSet() && What.Get()->IsButton(); }

    /** The words that it shows, before they are translated; null when it shows none */
    [[nodiscard]] const FString* FindText() const { return What.IsSet() ? What.Get()->FindText() : nullptr; }

    /** Its name, which the game and its children refer to */
    MPROPERTY(EditAnywhere, Tooltip("The name that the game finds it by"))
    FString Name;

    /** The widget it sits in, by name, as the file gives it; empty for the screen */
    MPROPERTY()
    FString Parent;

    /** The style it draws with, by name */
    MPROPERTY(EditAnywhere, Tooltip("The font and the colors, from the screen's style file"))
    FString Style;

    /** What it shows. A type that no module has now is kept as it is in the file, and shows nothing */
    MPROPERTY(EditAnywhere, Tooltip("What it shows. A module of the game can add more types"))
    TAnyOf<FWidgetContent> What = FPanelContent();

    /** Where it keeps to in its parent */
    MPROPERTY()
    EWidgetAnchor Anchor = EWidgetAnchor::TopLeft;

    /** How far inward from its anchor it sits, in units of the screen */
    MPROPERTY(EditAnywhere, Category("Layout"), Tooltip("How far inward from its anchor it sits, in units of the screen"))
    FVector2 Offset;

    /** Its size in units of the screen; 0 takes that of what it holds */
    MPROPERTY(EditAnywhere, Category("Layout"), ClampMin(0.0f), Tooltip("Width and height in units of the screen. 0 fits its words, or the items of a list"))
    FVector2 Size;

    /** The flag that shows it, by name, or !Name to show it while off */
    MPROPERTY(EditAnywhere, Advanced, Category("Bindings"), DisplayName("Visible When"), Tooltip("The flag that shows it. !Name shows it while the flag is off"))
    FString Visible;

    /** The color that it draws in, in place of the one of its style, by name */
    MPROPERTY(EditAnywhere, Advanced, Category("Bindings"), Tooltip("The color that replaces the color of the style"))
    FString Color;

    /** The bound screen point it sits on, by name; empty to sit in its parent */
    MPROPERTY(EditAnywhere, Advanced, Category("Bindings"), Tooltip("The point on the screen that it stays on"))
    FString Follow;

    /** The widget it sits in, by its place in the tree; -1 for the screen */
    int32 ParentIndex = -1;

    /** The line of its [[Node]] table in its file; 0 when no file placed it */
    int32 Line = 0;
};

// A screen of game UI: its widgets and the styles they use
struct FWidgetTree final
{
    /** The .style asset that names the widgets' styles */
    MPROPERTY(EditAnywhere, AssetType(FGameUIAssetTypes::Style), Tooltip("The fonts and colors that its widgets pick from"))
    FAssetId Styles;

    /** The width that its widgets need, in its own units; 0 when any does */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("How many units wide the screen is at least. Set it for a game on an upright phone: a narrow picture then makes the screen smaller instead of cutting it. 0 goes by the height alone"))
    float Width = 0.0f;

    /** The screen's height in its own units; the screen is scaled to fill the picture's height, unless its Width needs more room */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Tooltip("How many units high the screen is, at every resolution that has room for its Width"))
    float Height = 720.0f;

    /** The category of its words in the language files, as LWidgetTreesLibrary::GetCategory gives it */
    MPROPERTY(EditAnywhere, Tooltip("The category of its words in the language files, such as Menu.Pause. Empty is the name of this file"))
    FString Category;

    /** The widgets, each one right before the widgets in it */
    TArray<FWidgetNode> Nodes;

    /** The line of its [Widget] table in its file; 0 when it has none */
    int32 Line = 0;
};

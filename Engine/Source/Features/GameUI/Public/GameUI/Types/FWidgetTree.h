#pragma once

#include "Assets/Types/FAssetId.h"
#include "Assets/Types/FAssetsAssetTypes.h"
#include "Core/CoreMinimal.h"
#include "GameUI/Types/FGameUIAssetTypes.h"
#include "GameUI/Types/FWidgetObject.h"
#include "GameUI/Types/GameUITypes.h"

// One widget of a screen, as a .widget file describes it
struct FWidgetNode final
{
    /** Its name, which the game and its children refer to */
    MPROPERTY(EditAnywhere, Tooltip("The name that the game finds it by"))
    FString Name;

    /** What it is */
    MPROPERTY(EditAnywhere)
    EWidgetType Type = EWidgetType::Panel;

    /** For a Custom widget: the class of the game that draws it */
    MPROPERTY(EditAnywhere, EditCondition("Type == Custom"), Tooltip("The class of the game that draws it"))
    FString Class;

    /** The widget it sits in, by name, as the file gives it; empty for the screen */
    MPROPERTY()
    FString Parent;

    /** The style it draws with, by name */
    MPROPERTY(EditAnywhere, Tooltip("The font and the colors, from the screen's style file"))
    FString Style;

    /** Its text, where {Name} becomes the text bound to Name. Its category in the language files is the one of LWidgetTreesLibrary::GetCategory */
    MPROPERTY(EditAnywhere, Localized("Widgets"), EditCondition("Type == Text | Button"), Tooltip("The words. {Score} becomes what the game gives as Score"))
    FString Text;

    /** Where its text sits across its box */
    MPROPERTY(EditAnywhere, EditCondition("Type == Text | Button"), Tooltip("Where the words sit in the box"))
    EWidgetAlign Align = EWidgetAlign::Left;

    /** The texture an image shows */
    MPROPERTY(EditAnywhere, AssetType(FAssetsAssetTypes::Texture), EditCondition("Type == Image"))
    FAssetId Image;

    /** Where it keeps to in its parent */
    MPROPERTY()
    EWidgetAnchor Anchor = EWidgetAnchor::TopLeft;

    /** How far inward from its anchor it sits, in units of the screen */
    MPROPERTY(EditAnywhere, Category("Layout"), Tooltip("How far inward from its anchor it sits, in units of the screen"))
    FVector2 Offset;

    /** Its size in units of the screen; a text with no width takes its text's width */
    MPROPERTY(EditAnywhere, Category("Layout"), ClampMin(0.0f), Tooltip("Width and height in units of the screen. 0 fits a text to its words"))
    FVector2 Size;

    /** The number that fills a bar, by name */
    MPROPERTY(EditAnywhere, Category("Bindings"), DisplayName("Fill"), EditCondition("Type == Bar"),
        Tooltip("The number that fills it, from 0 to 1, such as Health, or Player.Health / Player.MaxHealth from a component"))
    FString Value;

    /** The flag that shows it, by name, or !Name to show it while off */
    MPROPERTY(EditAnywhere, Advanced, Category("Bindings"), DisplayName("Visible When"), Tooltip("The flag that shows it. !Name shows it while the flag is off"))
    FString Visible;

    /** The color that replaces its style's text or fill color, by name */
    MPROPERTY(EditAnywhere, Advanced, Category("Bindings"), Tooltip("The color that replaces the color of the style"))
    FString Color;

    /** The bound screen point it sits on, by name; empty to sit in its parent */
    MPROPERTY(EditAnywhere, Advanced, Category("Bindings"), Tooltip("The point on the screen that it stays on"))
    FString Follow;

    /** The widget it sits in, by its place in the tree; -1 for the screen */
    int32 ParentIndex = -1;

    /** For a Custom widget: its object */
    FWidgetObject Object;

    /** The line of its [[Node]] table in its file; 0 when no file placed it */
    int32 Line = 0;
};

// A screen of game UI: its widgets, parents before their children, and the styles they use
struct FWidgetTree final
{
    /** The .style asset that names the widgets' styles */
    MPROPERTY(EditAnywhere, AssetType(FGameUIAssetTypes::Style), Tooltip("The fonts and colors that its widgets pick from"))
    FAssetId Styles;

    /** The screen's height in its own units; the screen is scaled to fill the picture's height */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Tooltip("How many units high the screen is, at every resolution"))
    float Height = 720.0f;

    /** The category of its words in the language files, as LWidgetTreesLibrary::GetCategory gives it */
    MPROPERTY(EditAnywhere, Tooltip("The category of its words in the language files, such as Menu.Pause. Empty is the name of this file"))
    FString Category;

    /** The widgets, each parent before its children */
    TArray<FWidgetNode> Nodes;

    /** The line of its [Widget] table in its file; 0 when it has none */
    int32 Line = 0;
};

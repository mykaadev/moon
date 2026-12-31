#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "Core/Math/Types/FColor.h"
#include "GameUI/Types/FGameUIAssetTypes.h"

// One look of widgets, as a .style file names it
struct FWidgetStyle final
{
    /** The name widgets give */
    MPROPERTY(EditAnywhere, Tooltip("Widgets pick it by this name, so pick it again in them after a change"))
    FString Name;

    /** The font of texts and buttons */
    MPROPERTY(EditAnywhere, AssetType(FGameUIAssetTypes::Font), Tooltip("Empty uses the font of the tools"))
    FAssetId Font;

    /** The font's height in pixels */
    MPROPERTY(EditAnywhere, ClampMin(1.0f), Tooltip("The height of the text, in units of the screen"))
    float FontSize = 24.0f;

    /** The text's color */
    MPROPERTY(EditAnywhere, Tooltip("The text, the picture, and the knob of a stick"))
    FColor Color = FColor::White();

    /** The box's color behind the text */
    MPROPERTY(EditAnywhere, Tooltip("The box behind the widget"))
    FColor Background = FColor(0, 0, 0, 0);

    /** How round the corners of its box are, in units of the screen */
    MPROPERTY(EditAnywhere, ClampMin(0.0f), Tooltip("How round the corners of the box are, in units of the screen. Half of its height makes a circle of a square"))
    float Rounding = 0.0f;

    /** The color a bar fills with */
    MPROPERTY(EditAnywhere, Tooltip("The full part of a bar, and the plate below a stick"))
    FColor Fill = FColor::White();

    /** The box's color while a button has the focus or is held down */
    MPROPERTY(EditAnywhere, Tooltip("The box of the chosen button, and of one that is held down"))
    FColor FocusBackground = FColor(255, 255, 255, 40);

    /** The text's color while a button has the focus or is held down */
    MPROPERTY(EditAnywhere, Tooltip("The text of the chosen button, and of one that is held down"))
    FColor FocusColor = FColor::White();
};

// The styles of a .style file
struct FWidgetStyleSet final
{
    /** The styles, by name */
    TArray<FWidgetStyle> Styles;
};

#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "GameUI/FGameUIAssetTypes.h"
#include "Math/FColor.h"
#include "Reflection/PropertyMarkers.h"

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
    MPROPERTY(EditAnywhere, Tooltip("The text and the picture"))
    FColor Color = FColor::White();

    /** The box's color behind the text */
    MPROPERTY(EditAnywhere, Tooltip("The box behind the widget"))
    FColor Background = FColor(0, 0, 0, 0);

    /** The color a bar fills with */
    MPROPERTY(EditAnywhere, Tooltip("The full part of a bar"))
    FColor Fill = FColor::White();

    /** The box's color while a button has the focus */
    MPROPERTY(EditAnywhere, Tooltip("The box of the chosen button"))
    FColor FocusBackground = FColor(255, 255, 255, 40);

    /** The text's color while a button has the focus */
    MPROPERTY(EditAnywhere, Tooltip("The text of the chosen button"))
    FColor FocusColor = FColor::White();
};

// The styles of a .style file
struct FWidgetStyleSet final
{
    /** The styles, by name */
    TArray<FWidgetStyle> Styles;
};

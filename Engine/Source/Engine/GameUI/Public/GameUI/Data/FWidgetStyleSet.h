#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Math/FColor.h"

// One look of widgets, as a .style file names it
struct FWidgetStyle final
{
    /** The name widgets give */
    FString Name;

    /** The font of texts and buttons */
    FAssetId Font;

    /** The font's height in pixels */
    float FontSize = 24.0f;

    /** The text's color */
    FColor Color = FColor::White();

    /** The box's color behind the text */
    FColor Background = FColor(0, 0, 0, 0);

    /** The color a bar fills with */
    FColor Fill = FColor::White();

    /** The box's color while a button has the focus */
    FColor FocusBackground = FColor(255, 255, 255, 40);

    /** The text's color while a button has the focus */
    FColor FocusColor = FColor::White();
};

// The styles of a .style file
struct FWidgetStyleSet final
{
    /** The styles, by name */
    TArray<FWidgetStyle> Styles;
};

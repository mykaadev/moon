#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "Math/FColor.h"

// One look of widgets, as a .style file names it
struct FWidgetStyle final
{
    /** The name widgets give */
    FString Name{};

    /** The font of texts and buttons, and its height in pixels */
    FAssetId Font{};
    float FontSize = 24.0f;

    /** The text's color, the box's color behind it, and the color a bar fills with */
    FColor Color = FColor::White();
    FColor Background{0, 0, 0, 0};
    FColor Fill = FColor::White();

    /** The box's color and the text's while a button has the focus */
    FColor FocusBackground{255, 255, 255, 40};
    FColor FocusColor = FColor::White();
};

// The styles of a .style file
struct FWidgetStyleSet final
{
    /** The styles, by name */
    TArray<FWidgetStyle> Styles;
};

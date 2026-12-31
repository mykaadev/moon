#pragma once

#include "Assets/Types/FAssetId.h"
#include "Core/CoreMinimal.h"
#include "GameUI/Types/FWidgetStyleSet.h"
#include "GameUI/Types/GameUITypes.h"
#include "UI/Types/FUIFont.h"

// What a widget draws itself with
struct FWidgetDrawing final
{
public: // Functions
    /** Own, or the color that the widget reads by name in place of it */
    [[nodiscard]] FColor GetColor(FColor Own) const { return Bound != nullptr ? *Bound : Own; }

    /** Draws Text in the font of the style, across the box as Align says and in the middle of its height */
    void DrawText(FStringView Text, EWidgetAlign Align, FColor Color) const;

    /** Draws a texture over the box, tinted by Color; nothing while it loads or for no texture */
    void DrawImage(FAssetId Image, FColor Color) const;

public: // Variables
    /** Where to draw */
    const class WUICanvasWidget& Canvas;

    /** The box of the widget, in points from the corner of the canvas */
    const FWidgetRect& Rect;

    /** The values that the widget reads */
    const class FWidgetValues& Values;

    /** The style of the widget */
    const FWidgetStyle& Style;

    /** The words of the widget with their values, in the language of the player */
    const FString& Words;

    /** Gives other words in the language of the player */
    const class SLocalizationSubsystem& Localization;

    /** Gives textures */
    class SRenderAssetsSubsystem& Assets;

    /** The color that the widget reads by name, or null */
    const FColor* Bound = nullptr;

    /** The font of the style */
    FUIFont Font;

    /** Points per unit of the screen */
    float Scale = 1.0f;

    /** True for the chosen button, and for what is inside it */
    bool bFocused = false;

    /** The mouse button or the finger that holds it; null for none */
    const struct FWidgetHold* Hold = nullptr;
};

#pragma once

#include "Assets/FAssetId.h"
#include "CoreMinimal.h"
#include "GameUI/GameUITypes.h"
#include "UI/Data/FUIFont.h"
#include "UI/UITypes.h"

class MRenderAssets;
class MWidgetScreen;
class SUICanvas;

// Draws a widget screen: each shown widget's box, bar, image or text, where the screen last placed it
class SWidgetScreen final
{
public: // Functions
    SWidgetScreen() = delete;

    /** Draws Screen's shown widgets with Canvas, at Scale pixels to each unit of its tree */
    static void DrawWidgets(const SUICanvas& Canvas, const MWidgetScreen& Screen, const FWidgetBindings& Bindings, float Scale);

private: // Functions
    /** Draws the widget at Index in Screen's tree */
    static void DrawWidget(const SUICanvas& Canvas, const MWidgetScreen& Screen, int32 Index, const FWidgetBindings& Bindings, float Scale);

    /** Draws the texture Image over Rect tinted by Color, and asks Assets to load it while it is not loaded */
    static void DrawImage(const SUICanvas& Canvas, MRenderAssets& Assets, FAssetId Image, const FWidgetRect& Rect, FColor Color);

    /** Draws Text in Font, at FontSize pixels and in Color, aligned in Rect by Align and centered across its height */
    static void DrawText(const SUICanvas& Canvas, FUIFont Font, EWidgetAlign Align, const FWidgetRect& Rect, FStringView Text, float FontSize, FColor Color);
};
